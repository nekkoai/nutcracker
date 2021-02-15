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

// Kernel parameters matching original add_vector kernel
struct MyVectors {
  int* a;        // Input array A
  int* b;        // Input array B
  int* result;   // Output array
  int numElements;
};

// Simple argument parsing
struct LauncherArgs {
  std::string kernel_path = "add_vector.elf";  // Default to the provided binary
  std::string device_type = "silicon";         // Default to silicon hardware
  int num_elements = 1024;
  
  void parse(int argc, char* argv[]) {
    for (int i = 1; i < argc; i++) {
      std::string arg = argv[i];
      if (arg == "--kernel_path" && i + 1 < argc) {
        kernel_path = argv[++i];
      } else if (arg == "--device_type" && i + 1 < argc) {
        device_type = argv[++i];
      } else if (arg == "--num_elements" && i + 1 < argc) {
        num_elements = std::stoi(argv[++i]);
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
    auto handle = worker->addDefaultLogger("original_add_vector_launcher", "/tmp");
    initializeLogging(worker.get());
    std::cout << "Logger initialized successfully" << std::endl;
    
    LauncherArgs args;
    args.parse(argc, argv);
    
    std::cout << "Using kernel: " << args.kernel_path << std::endl;
    std::cout << "Device type: " << args.device_type << std::endl;
    std::cout << "Number of elements: " << args.num_elements << std::endl;
    
    // Create test vectors
    std::vector<int> hostA(args.num_elements);
    std::vector<int> hostB(args.num_elements);
    std::vector<int> hostResult(args.num_elements, 0);
    std::vector<int> expectedResult(args.num_elements);
    
    // Fill with test data
    for (int i = 0; i < args.num_elements; i++) {
      hostA[i] = i + 1;
      hostB[i] = (i + 1) * 2;
      expectedResult[i] = hostA[i] + hostB[i];  // Expected: (i+1) + (i+1)*2 = (i+1)*3
    }
    
    std::cout << "Test data: A[0-3] = [" << hostA[0] << ", " << hostA[1] << ", " << hostA[2] << ", " << hostA[3] << "]" << std::endl;
    std::cout << "Test data: B[0-3] = [" << hostB[0] << ", " << hostB[1] << ", " << hostB[2] << ", " << hostB[3] << "]" << std::endl;
    std::cout << "Expected : R[0-3] = [" << expectedResult[0] << ", " << expectedResult[1] << ", " << expectedResult[2] << ", " << expectedResult[3] << "]" << std::endl;
    
    // Create device layer and runtime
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
    
    // Allocate buffers on device
    const size_t arraySize = args.num_elements * sizeof(int);
    std::cout << "Allocating device buffers (" << arraySize << " bytes each)..." << std::endl;
    auto deviceA = runtime->mallocDevice(device, arraySize);
    auto deviceB = runtime->mallocDevice(device, arraySize);
    auto deviceResult = runtime->mallocDevice(device, arraySize);
    
    std::cout << "Device A at: " << deviceA << std::endl;
    std::cout << "Device B at: " << deviceB << std::endl;
    std::cout << "Device Result at: " << deviceResult << std::endl;
    
    // Copy host arrays to device
    std::cout << "Copying arrays to device..." << std::endl;
    runtime->memcpyHostToDevice(stream, reinterpret_cast<const std::byte*>(hostA.data()), deviceA, arraySize);
    runtime->memcpyHostToDevice(stream, reinterpret_cast<const std::byte*>(hostB.data()), deviceB, arraySize);
    runtime->memcpyHostToDevice(stream, reinterpret_cast<const std::byte*>(hostResult.data()), deviceResult, arraySize);
    runtime->waitForStream(stream);
    
    // Clear host result array to verify download works
    std::cout << "Clearing host result array to verify download..." << std::endl;
    std::fill(hostResult.begin(), hostResult.end(), -999);
    std::cout << "Host result cleared: [" << hostResult[0] << ", " << hostResult[1] << ", " << hostResult[2] << ", " << hostResult[3] << "]" << std::endl;
    
    // Setup kernel parameters
    MyVectors params{
      reinterpret_cast<int*>(deviceA),        // a pointer on device
      reinterpret_cast<int*>(deviceB),        // b pointer on device  
      reinterpret_cast<int*>(deviceResult),   // result pointer on device
      args.num_elements
    };
    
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
    
    // Copy result back from device
    std::cout << "Copying result back from device..." << std::endl;
    runtime->memcpyDeviceToHost(stream, deviceResult, reinterpret_cast<std::byte*>(hostResult.data()), arraySize);
    runtime->waitForStream(stream);
    
    // Free buffers
    runtime->freeDevice(device, deviceA);
    runtime->freeDevice(device, deviceB);
    runtime->freeDevice(device, deviceResult);
    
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
      std::cout << "Result  : R[0-3] = [" << hostResult[0] << ", " << hostResult[1] << ", " << hostResult[2] << ", " << hostResult[3] << "]" << std::endl;
      std::cout << "Expected: R[0-3] = [" << expectedResult[0] << ", " << expectedResult[1] << ", " << expectedResult[2] << ", " << expectedResult[3] << "]" << std::endl;
      
      // Verify first few elements and overall success
      bool success = true;
      int errorCount = 0;
      for (int i = 0; i < args.num_elements && errorCount < 10; i++) {
        if (hostResult[i] != expectedResult[i]) {
          if (errorCount == 0) {
            std::cout << "Mismatches found:" << std::endl;
          }
          std::cout << "  Index " << i << ": got " << hostResult[i] << ", expected " << expectedResult[i] << std::endl;
          success = false;
          errorCount++;
        }
      }
      
      if (success) {
        std::cout << "SUCCESS: Vector addition completed correctly!" << std::endl;
      } else {
        std::cout << "FAILURE: Results don't match expected values (" << errorCount << "+ errors)" << std::endl;
      }
    }
    
    // Cleanup
    runtime->unloadCode(kernel);
    runtime->destroyStream(stream);
    
    // Return success only if no errors and results match
    bool overallSuccess = !hasErrors && (hasErrors ? false : (hostResult == expectedResult));
    return overallSuccess ? 0 : 1;
    
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return 1;
  }
}