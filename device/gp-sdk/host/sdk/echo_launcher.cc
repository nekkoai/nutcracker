//******************************************************************************
// Copyright (C) 2019, Esperanto Technologies Inc.
// The copyright to the computer program(s) herein is the
// property of Esperanto Technologies, Inc. All Rights Reserved.
// The program(s) may be used and/or copied only with
// the written permission of Esperanto Technologies and
// in accordance with the terms and conditions stipulated in the
// agreement/contract under which the program(s) have been supplied.
//------------------------------------------------------------------------------

#include <iostream>
#include <vector>
#include <fstream>
#include <memory>
#include <cstdlib>
#include <chrono>
#include <random>
#include <string>
#include <cstring>

// Essential esperanto-tools-libs includes
#include "runtime/IRuntime.h"
#include "device-layer/IDeviceLayer.h"
#include "sw-sysemu/SysEmuOptions.h"

// For logging initialization
#include <hostUtils/logging/Logger.h>
#include <g3log/g3log.hpp>

// For getSysemuDefaultOptions
#include <limits>
#include <experimental/filesystem>

namespace fs = std::experimental::filesystem;

// Default sysemu options
inline emu::SysEmuOptions getSysemuDefaultOptions() {
  constexpr uint64_t kSysEmuMaxCycles = std::numeric_limits<uint64_t>::max();
  constexpr uint64_t kSysEmuMinionShiresMask = 0x1FFFFFFFFu;

  emu::SysEmuOptions sysEmuOptions;
  sysEmuOptions.maxCycles = kSysEmuMaxCycles;
  sysEmuOptions.minionShiresMask = kSysEmuMinionShiresMask;
  return sysEmuOptions;
}

// Echo kernel parameters (must match echo.c)
#define INPUT_DATA 0x4000 /* 16 KB */

struct EchoParams {
    char input[INPUT_DATA];  // 16KB input buffer
    char* output;            // Pointer to output buffer on device
};

// Simple argument parsing
struct LauncherArgs {
  std::string kernel_path;
  std::string device_type = "silicon";
  
  void parse(int argc, char* argv[]) {
    for (int i = 1; i < argc; i++) {
      std::string arg = argv[i];
      if (arg == "--kernel_path" && i + 1 < argc) {
        kernel_path = argv[++i];
      } else if (arg == "--device_type" && i + 1 < argc) {
        device_type = argv[++i];
      }
    }
  }
};

// Read kernel ELF file
std::vector<std::byte> readKernelFile(const std::string& path) {
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  if (!file) {
    throw std::runtime_error("Cannot open kernel file: " + path);
  }
  
  auto size = file.tellg();
  file.seekg(0, std::ios::beg);
  
  std::vector<std::byte> buffer(size);
  file.read(reinterpret_cast<char*>(buffer.data()), size);
  return buffer;
}

// Create device layer based on type
std::shared_ptr<dev::IDeviceLayer> createDeviceLayer(const std::string& type) {
  if (type == "silicon") {
    return dev::IDeviceLayer::createPcieDeviceLayer();
  } else if (type == "sysemu") {
    auto opts = getSysemuDefaultOptions();
    std::vector<emu::SysEmuOptions> optsVec = {opts};
    return dev::IDeviceLayer::createSysEmuDeviceLayer(optsVec);
  }
  throw std::runtime_error("Unknown device type: " + type);
}

int main(int argc, char* argv[]) {
  try {
    // Initialize logging
    std::cout << "Initializing logger..." << std::endl;
    auto worker = g3::LogWorker::createLogWorker();
    auto handle = worker->addDefaultLogger("echo_launcher", "/tmp");
    initializeLogging(worker.get());
    std::cout << "Logger initialized successfully" << std::endl;
    
    LauncherArgs args;
    args.parse(argc, argv);
    
    if (args.kernel_path.empty()) {
      std::cerr << "Usage: " << argv[0] << " --kernel_path <path> [--device_type silicon|sysemu]" << std::endl;
      return 1;
    }
    
    std::cout << "Using kernel: " << args.kernel_path << std::endl;
    std::cout << "Device type: " << args.device_type << std::endl;
    std::cout << "Echo buffer size: " << INPUT_DATA << " bytes" << std::endl;
    
    // Create test input data
    std::vector<char> hostInput(INPUT_DATA);
    std::vector<char> hostOutput(INPUT_DATA, 0);
    
    // Fill input with a recognizable pattern
    const std::string pattern = "Hello World! This is echo test data. ";
    for (int i = 0; i < INPUT_DATA; i++) {
      hostInput[i] = pattern[i % pattern.length()];
    }
    
    std::cout << "Input pattern (first 64 chars): ";
    for (int i = 0; i < 64; i++) {
      std::cout << hostInput[i];
    }
    std::cout << std::endl;
    
    // Create device layer and runtime
    auto deviceLayer = createDeviceLayer(args.device_type);
    auto options = rt::getDefaultOptions();
    if (args.device_type == "sysemu") {
      options.checkDeviceApiVersion_ = false;
    }
    auto runtime = rt::IRuntime::create(deviceLayer, options);
    
    // Get devices and create stream
    auto devices = runtime->getDevices();
    if (devices.empty()) {
      throw std::runtime_error("No devices available");
    }
    auto device = devices[0];
    auto stream = runtime->createStream(device);
    
    // Load kernel
    auto kernelData = readKernelFile(args.kernel_path);
    auto loadResult = runtime->loadCode(stream, kernelData.data(), kernelData.size());
    runtime->waitForEvent(loadResult.event_);
    auto kernel = loadResult.kernel_;
    
    std::cout << "Kernel loaded successfully at address: 0x" << std::hex << loadResult.loadAddress_ << std::dec << std::endl;
    
    // Allocate output buffer on device (input is embedded in params)
    std::cout << "Allocating device output buffer (" << INPUT_DATA << " bytes)..." << std::endl;
    auto deviceOutput = runtime->mallocDevice(device, INPUT_DATA);
    
    std::cout << "Device output buffer at: " << deviceOutput << std::endl;
    
    // Copy host output buffer (zeros) to device to initialize
    runtime->memcpyHostToDevice(stream, reinterpret_cast<const std::byte*>(hostOutput.data()), deviceOutput, INPUT_DATA);
    runtime->waitForStream(stream);
    
    // Setup kernel parameters - input is embedded, output is device pointer
    EchoParams params;
    std::memcpy(params.input, hostInput.data(), INPUT_DATA);  // Copy input data into params
    params.output = reinterpret_cast<char*>(deviceOutput);    // Point to device buffer
    
    // Clear host output to verify download works
    std::cout << "Clearing host output buffer to verify download..." << std::endl;
    std::fill(hostOutput.begin(), hostOutput.end(), 0);
    
    // Setup kernel launch options
    rt::KernelLaunchOptions kOpts;
    kOpts.setShireMask(0x1); // Single shire
    kOpts.setBarrier(true);
    kOpts.setFlushL3(false);
    
    // Set up error detection callbacks
    std::cout << "Setting up error detection callbacks..." << std::endl;
    bool kernelAborted = false;
    std::string abortReason = "";
    
    runtime->setOnKernelAbortedErrorCallback([&kernelAborted, &abortReason](rt::EventId event, std::byte* context, size_t size, std::function<void()> freeResources) {
        std::cout << "=== KERNEL ABORT DETECTED ===" << std::endl;
        std::cout << "Event ID: " << static_cast<uint64_t>(event) << std::endl;
        std::cout << "Context size: " << size << " bytes" << std::endl;
        kernelAborted = true;
        abortReason = "Kernel called et_abort()";
        freeResources();
    });
    
    runtime->setOnStreamErrorsCallback([](rt::EventId eventId, const rt::StreamError& error) {
        std::cout << "=== STREAM ERROR DETECTED ===" << std::endl;
        std::cout << "Event ID: " << static_cast<uint64_t>(eventId) << std::endl;
        std::cout << "Error: " << error.getString() << std::endl;
    });
    
    // Launch kernel
    std::cout << "Launching echo kernel..." << std::endl;
    auto start = std::chrono::high_resolution_clock::now();
    runtime->kernelLaunch(stream, kernel, reinterpret_cast<std::byte*>(&params), sizeof(params), kOpts);
    
    // Wait for kernel execution to complete
    runtime->waitForStream(stream);
    std::cout << "Kernel execution completed" << std::endl;
    auto end = std::chrono::high_resolution_clock::now();
    
    // Check for stream errors
    std::cout << "Checking for stream errors..." << std::endl;
    auto streamErrors = runtime->retrieveStreamErrors(stream);
    bool hasErrors = !streamErrors.empty() || kernelAborted;
    
    // Copy result back from device
    std::cout << "Copying echoed data back from device..." << std::endl;
    runtime->memcpyDeviceToHost(stream, deviceOutput, reinterpret_cast<std::byte*>(hostOutput.data()), INPUT_DATA);
    runtime->waitForStream(stream);
    
    // Free buffers
    runtime->freeDevice(device, deviceOutput);
    
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    std::cout << "Kernel execution time: " << duration << " microseconds" << std::endl;
    
    // Report any errors found
    if (hasErrors) {
      std::cout << "\n=== ERROR SUMMARY ===" << std::endl;
      
      if (kernelAborted) {
        std::cout << "KERNEL ABORT: " << abortReason << std::endl;
      }
      
      if (!streamErrors.empty()) {
        std::cout << "STREAM ERRORS (" << streamErrors.size() << "):" << std::endl;
        for (const auto& error : streamErrors) {
          std::cout << "  - " << error.getString() << std::endl;
          std::cout << "    Error Code: " << static_cast<int>(error.errorCode_) << std::endl;
        }
      }
      
      std::cout << "FAILURE: Kernel execution failed with errors" << std::endl;
    } else {
      // Check results only if no errors occurred
      std::cout << "Output pattern (first 64 chars): ";
      for (int i = 0; i < 64; i++) {
        std::cout << hostOutput[i];
      }
      std::cout << std::endl;
      
      // DEBUG: Show raw hex bytes to examine config dump structure
      std::cout << "Raw output bytes (first 80 bytes): ";
      for (int i = 0; i < 80; i++) {
        printf("%02x ", (unsigned char)hostOutput[i]);
        if ((i + 1) % 16 == 0) std::cout << std::endl << "                                     ";
      }
      std::cout << std::endl;
      
      // Verify the echo worked by comparing input and output
      bool success = true;
      int errorCount = 0;
      for (int i = 0; i < INPUT_DATA; i++) {
        if (hostOutput[i] != hostInput[i]) {
          if (errorCount == 0) {
            std::cout << "Echo mismatches found:" << std::endl;
          }
          std::cout << "  Index " << i << ": input='" << hostInput[i] << "' (0x" << std::hex << (int)(unsigned char)hostInput[i] << std::dec 
                    << "), output='" << hostOutput[i] << "' (0x" << std::hex << (int)(unsigned char)hostOutput[i] << std::dec << ")" << std::endl;
          success = false;
          errorCount++;
        }
      }
      
      if (success) {
        std::cout << "SUCCESS: Echo kernel copied all " << INPUT_DATA << " bytes correctly!" << std::endl;
      } else {
        std::cout << "FAILURE: Echo output doesn't match input (" << errorCount << "+ errors)" << std::endl;
      }
    }
    
    // Cleanup
    runtime->unloadCode(kernel);
    runtime->destroyStream(stream);
    
    // Return success only if no errors and echo worked
    bool overallSuccess = !hasErrors && (hasErrors ? false : (hostOutput == hostInput));
    return overallSuccess ? 0 : 1;
    
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return 1;
  }
}
