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

// Default sysemu options (copied from TestUtils.h pattern)
inline emu::SysEmuOptions getSysemuDefaultOptions() {
  constexpr uint64_t kSysEmuMaxCycles = std::numeric_limits<uint64_t>::max();
  constexpr uint64_t kSysEmuMinionShiresMask = 0x1FFFFFFFFu;

  emu::SysEmuOptions sysEmuOptions;
  sysEmuOptions.maxCycles = kSysEmuMaxCycles;
  sysEmuOptions.minionShiresMask = kSysEmuMinionShiresMask;
  return sysEmuOptions;
}

// Kernel parameters - pointer to buffer on device (must match device kernel)
struct KernelParams {
  int* buffer;  // Pointer to 16-byte buffer (4 integers) on device
};

// Simple argument parsing
struct LauncherArgs {
  std::string kernel_path;
  std::string device_type = "silicon";  // Default to silicon hardware
  int num_elements = 1024;
  bool test_error = false;  // Test error handling by passing wrong values
  
  void parse(int argc, char* argv[]) {
    for (int i = 1; i < argc; i++) {
      std::string arg = argv[i];
      if (arg == "--kernel_path" && i + 1 < argc) {
        kernel_path = argv[++i];
      } else if (arg == "--device_type" && i + 1 < argc) {
        device_type = argv[++i];
      } else if (arg == "--num_elements" && i + 1 < argc) {
        num_elements = std::stoi(argv[++i]);
      } else if (arg == "--test_error") {
        test_error = true;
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
    // Initialize logging (required for esperanto-tools-libs)
    std::cout << "Initializing logger..." << std::endl;
    auto worker = g3::LogWorker::createLogWorker();
    auto handle = worker->addDefaultLogger("add_vector_launcher", "/tmp");
    initializeLogging(worker.get());
    std::cout << "Logger initialized successfully" << std::endl;
    
    LauncherArgs args;
    args.parse(argc, argv);
    
    if (args.kernel_path.empty()) {
      std::cerr << "Usage: " << argv[0] << " --kernel_path <path> [--device_type silicon|sysemu] [--num_elements N] [--test_error]" << std::endl;
      return 1;
    }
    
    // Create test buffer (16 bytes = 4 integers)
    // Use wrong values if testing error handling
    std::vector<int> hostBuffer = args.test_error ? 
      std::vector<int>{10, 20, 30, 99} :  // Wrong value (99 instead of 40) - will trigger et_abort()
      std::vector<int>{10, 20, 30, 40};   // Correct values
    std::vector<int> expectedBuffer = {11, 21, 31, 41};  // After increment (only if no error)
    
    std::cout << "Running buffer increment kernel on " << args.device_type << std::endl;
    if (args.test_error) {
      std::cout << "*** ERROR TESTING MODE - Using invalid buffer values ***" << std::endl;
    }
    std::cout << "Initial buffer: [" << hostBuffer[0] << ", " << hostBuffer[1] 
              << ", " << hostBuffer[2] << ", " << hostBuffer[3] << "]" << std::endl;
    
    // Create device layer and runtime (following RuntimeFixture pattern)
    auto deviceLayer = createDeviceLayer(args.device_type);
    auto options = rt::getDefaultOptions();
    if (args.device_type == "sysemu") {
      options.checkDeviceApiVersion_ = false; // Often needed for sysemu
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
    
    std::cout << "Kernel loaded successfully" << std::endl;
    
    // Allocate buffer on device (16 bytes = 4 integers)
    const size_t bufferSize = hostBuffer.size() * sizeof(int);
    std::cout << "Allocating device buffer (" << bufferSize << " bytes)..." << std::endl;
    auto deviceBuffer = runtime->mallocDevice(device, bufferSize);
    
    // Copy host buffer to device
    std::cout << "Copying buffer to device..." << std::endl;
    runtime->memcpyHostToDevice(stream, reinterpret_cast<const std::byte*>(hostBuffer.data()), deviceBuffer, bufferSize);
    runtime->waitForStream(stream);
    
    // Clear host buffer to verify download works
    std::cout << "Clearing host buffer to verify download..." << std::endl;
    std::fill(hostBuffer.begin(), hostBuffer.end(), 0);
    std::cout << "Host buffer cleared: [" << hostBuffer[0] << ", " << hostBuffer[1] 
              << ", " << hostBuffer[2] << ", " << hostBuffer[3] << "]" << std::endl;
    
    // Setup kernel parameters - pointer to device buffer
    KernelParams params{
      reinterpret_cast<int*>(deviceBuffer)  // buffer pointer on device
    };
    
    std::cout << "Device buffer allocated at: " << deviceBuffer << std::endl;
    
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
        freeResources(); // Must call this to free resources
    });
    
    runtime->setOnStreamErrorsCallback([](rt::EventId eventId, const rt::StreamError& error) {
        std::cout << "=== STREAM ERROR DETECTED ===" << std::endl;
        std::cout << "Event ID: " << static_cast<uint64_t>(eventId) << std::endl;
        std::cout << "Error: " << error.getString() << std::endl;
    });
    
    // Launch kernel
    std::cout << "Launching kernel..." << std::endl;
    auto start = std::chrono::high_resolution_clock::now();
    runtime->kernelLaunch(stream, kernel, reinterpret_cast<std::byte*>(&params), sizeof(params), kOpts);
    
    // Wait for kernel execution to complete
    runtime->waitForStream(stream);
    std::cout << "Kernel execution completed" << std::endl;
    auto end = std::chrono::high_resolution_clock::now();
    
    // Check for stream errors after kernel execution
    std::cout << "Checking for stream errors..." << std::endl;
    auto streamErrors = runtime->retrieveStreamErrors(stream);
    bool hasErrors = !streamErrors.empty() || kernelAborted;
    
    // Copy modified buffer back from device
    std::cout << "Copying modified buffer back from device..." << std::endl;
    std::vector<int> resultBuffer(hostBuffer.size());
    runtime->memcpyDeviceToHost(stream, deviceBuffer, reinterpret_cast<std::byte*>(resultBuffer.data()), bufferSize);
    runtime->waitForStream(stream);
    
    // Free buffers
    runtime->freeDevice(device, deviceBuffer);
    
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
      std::cout << "Result buffer: [" << resultBuffer[0] << ", " << resultBuffer[1] 
                << ", " << resultBuffer[2] << ", " << resultBuffer[3] << "]" << std::endl;
      std::cout << "Expected buffer: [" << expectedBuffer[0] << ", " << expectedBuffer[1] 
                << ", " << expectedBuffer[2] << ", " << expectedBuffer[3] << "]" << std::endl;
      
      bool success = (resultBuffer == expectedBuffer);
      
      if (success) {
        std::cout << "SUCCESS: Kernel incremented buffer correctly!" << std::endl;
      } else {
        std::cout << "FAILURE: Buffer values don't match expected results" << std::endl;
      }
    }
    
    // Cleanup
    runtime->unloadCode(kernel);
    runtime->destroyStream(stream);
    
    // Return success only if no errors and results match
    bool overallSuccess = !hasErrors && (hasErrors ? false : (resultBuffer == expectedBuffer));
    return overallSuccess ? 0 : 1;
    
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return 1;
  }
}