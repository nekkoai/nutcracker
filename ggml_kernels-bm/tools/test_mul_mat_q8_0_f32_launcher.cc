//******************************************************************************
// Test Launcher for MUL_MAT Q8_0 x F32 Kernel
// Tests matrix multiplication: C[M,N] = A[M,K] * B[K,N] where A is q8_0, B and C are f32
//******************************************************************************

#include <iostream>
#include <vector>
#include <fstream>
#include <memory>
#include <cstdlib>
#include <chrono>
#include <random>
#include <string>
#include <cmath>

// Essential esperanto-tools-libs includes
#include "runtime/IRuntime.h"
#include "device-layer/IDeviceLayer.h"

// For logging initialization
#include <hostUtils/logging/Logger.h>
#include <g3log/g3log.hpp>

#include "ggml_test_utils.h"

// Forward declarations
std::vector<std::byte> readKernelFile(const std::string& path);
std::shared_ptr<dev::IDeviceLayer> createDeviceLayer();

// Hardcoded test configuration
struct TestConfig {
    const std::string kernel_path = "/opt/nekko/ggml/kernels/mul_mat_q8_0_f32.elf";
    const std::string device_type = "silicon";  // Use real hardware
    const int M = 2;    // Matrix dimensions for testing - smaller for clarity
    const int K = 32;   // Must be multiple of 32 for Q8_0
    const int N = 2;    // Smaller for clarity
};

// Test runner class for matrix multiplication kernels
class MulMatTestRunner {
private:
    TestConfig config;

public:
    MulMatTestRunner() {
        // Initialize logging
        std::cout << "Initializing logger..." << std::endl;
        auto worker = g3::LogWorker::createLogWorker();
        auto handle = worker->addDefaultLogger("mul_mat_test", "/tmp");
        initializeLogging(worker.get());
        std::cout << "Logger initialized successfully" << std::endl;
    }
    
    // Run a single test with provided tensor data
    bool runTest(const std::string& testName,
                const std::vector<block_q8_0>& A_blocks,
                const std::vector<float>& B_data,
                const std::vector<float>& expected_C) {
        
        std::cout << "\n=== " << testName << " ===" << std::endl;
        std::cout << "Matrix dimensions: A[" << config.M << "," << config.K << "] x B[" << config.K << "," << config.N << "] = C[" << config.M << "," << config.N << "]" << std::endl;
        
        // Create device layer and runtime
        auto deviceLayer = createDeviceLayer();
        auto options = rt::getDefaultOptions();
        auto runtime = rt::IRuntime::create(deviceLayer, options);
        
        // Get device and create stream
        auto devices = runtime->getDevices();
        if (devices.empty()) {
            throw std::runtime_error("No devices available");
        }
        auto device = devices[0];
        auto stream = runtime->createStream(device);
        
        // Load kernel
        auto kernelData = readKernelFile(config.kernel_path);
        auto loadResult = runtime->loadCode(stream, kernelData.data(), kernelData.size());
        runtime->waitForEvent(loadResult.event_);
        auto kernel = loadResult.kernel_;
        
        std::cout << "Kernel loaded successfully" << std::endl;
        
        // Create tensor structures following GGML matrix multiplication convention
        // For A[M,K] × B[K,N] → C[M,N], GGML expects:
        auto src0 = TensorHelper::createQ8_0Tensor(config.K, config.M);  // A matrix: ne=[K,M] 
        auto src1 = TensorHelper::createF32Tensor(config.K, config.N);   // B matrix: ne=[K,N]
        auto dst = TensorHelper::createF32Tensor(config.M, config.N);    // C matrix: ne=[M,N]
        
        // Print tensor dimensions and strides for debugging
        std::cout << "\n=== Tensor Layout Debug Info ===" << std::endl;
        std::cout << "src0 (A - Q8_0): ne=[" << src0.ne[0] << "," << src0.ne[1] << "," << src0.ne[2] << "," << src0.ne[3] 
                  << "] nb=[" << src0.nb[0] << "," << src0.nb[1] << "," << src0.nb[2] << "," << src0.nb[3] << "]" << std::endl;
        std::cout << "src1 (B - F32):  ne=[" << src1.ne[0] << "," << src1.ne[1] << "," << src1.ne[2] << "," << src1.ne[3] 
                  << "] nb=[" << src1.nb[0] << "," << src1.nb[1] << "," << src1.nb[2] << "," << src1.nb[3] << "]" << std::endl;
        std::cout << "dst  (C - F32):  ne=[" << dst.ne[0] << "," << dst.ne[1] << "," << dst.ne[2] << "," << dst.ne[3] 
                  << "] nb=[" << dst.nb[0] << "," << dst.nb[1] << "," << dst.nb[2] << "," << dst.nb[3] << "]" << std::endl;
        
        // Allocate device memory
        size_t A_size = TensorHelper::getDataSize(src0);
        size_t B_size = TensorHelper::getDataSize(src1);
        size_t C_size = TensorHelper::getDataSize(dst);
        
        auto deviceA = runtime->mallocDevice(device, A_size);
        auto deviceB = runtime->mallocDevice(device, B_size);
        auto deviceC = runtime->mallocDevice(device, C_size);
        
        // Copy input data to device
        runtime->memcpyHostToDevice(stream, reinterpret_cast<const std::byte*>(A_blocks.data()), deviceA, A_size);
        runtime->memcpyHostToDevice(stream, reinterpret_cast<const std::byte*>(B_data.data()), deviceB, B_size);
        runtime->waitForStream(stream);
        
        // Set up tensor data pointers
        src0.data = deviceA;
        src1.data = deviceB;
        dst.data = deviceC;
        
        // Create kernel parameters
        ggml_et_binary_params params{src0, src1, dst};
        
        // Setup kernel launch options
        rt::KernelLaunchOptions kOpts;
        kOpts.setShireMask(0xFFFFFFFF);
        kOpts.setBarrier(true);
        kOpts.setFlushL3(true);
        
        // Launch kernel
        std::cout << "Launching kernel..." << std::endl;
        auto start = std::chrono::high_resolution_clock::now();
        runtime->kernelLaunch(stream, kernel, reinterpret_cast<std::byte*>(&params), sizeof(params), kOpts);
        
        // Wait for completion
        runtime->waitForStream(stream);
        auto end = std::chrono::high_resolution_clock::now();
        std::cout << "Kernel execution completed" << std::endl;
        
        // Copy result back from device
        std::vector<float> actual_C(config.M * config.N);
        runtime->memcpyDeviceToHost(stream, deviceC, reinterpret_cast<std::byte*>(actual_C.data()), C_size);
        runtime->waitForStream(stream);
        
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        std::cout << "Kernel execution time: " << duration << " microseconds" << std::endl;
        
        // Free device memory and cleanup
        runtime->freeDevice(device, deviceA);
        runtime->freeDevice(device, deviceB);
        runtime->freeDevice(device, deviceC);
        runtime->unloadCode(kernel);
        runtime->destroyStream(stream);
        
        // Compare results
        bool success = compareResults(expected_C, actual_C);
        
        std::cout << (success ? "✅ PASS" : "❌ FAIL") << ": " << testName << std::endl;
        return success;
    }

private:
    bool compareResults(const std::vector<float>& expected, const std::vector<float>& actual) {
        std::cout << "\n=== Results Comparison ===" << std::endl;
        bool success = true;
        float maxError = 0.0f;
        
        std::cout << "Expected vs Actual (first 16 elements):" << std::endl;
        for (int i = 0; i < std::min(16, (int)expected.size()); i++) {
            float exp = expected[i];
            float act = actual[i];
            float error = std::abs(exp - act);
            maxError = std::max(maxError, error);
            
            std::cout << "  [" << i << "] " << std::fixed << std::setprecision(6) 
                      << exp << " vs " << act << " (error: " << error << ")";
            if (error > 1e-5) {
                std::cout << " *** MISMATCH ***";
                success = false;
            }
            std::cout << std::endl;
        }
        
        std::cout << "Maximum error: " << maxError << std::endl;
        return success && maxError < 1e-5;
    }
};

// Test data generators
class TestCases {
public:
    // Compute expected result using CPU reference implementation
    static std::vector<float> computeExpectedResult(const std::vector<block_q8_0>& A_blocks,
                                                   const std::vector<float>& B, 
                                                   int M, int K, int N) {
        std::vector<float> C(M * N, 0.0f);
        const int K_blocks = K / QK8_0;
        
        // Reference matrix multiplication: C[m,n] = sum_k(A[m,k] * B[k,n])
        for (int m = 0; m < M; m++) {
            for (int n = 0; n < N; n++) {
                float sum = 0.0f;
                
                // Accumulate over K dimension (block by block)
                for (int kb = 0; kb < K_blocks; kb++) {
                    const block_q8_0& a_block = A_blocks[m * K_blocks + kb];
                    float scale = TensorHelper::fp16_to_fp32(a_block.d);
                    
                    // Accumulate within this 32-element block
                    for (int k = 0; k < QK8_0; k++) {
                        int k_global = kb * QK8_0 + k;
                        float a_val = (float)a_block.qs[k] * scale;
                        float b_val = B[k_global * N + n];
                        sum += a_val * b_val;
                    }
                }
                
                C[m * N + n] = sum;
            }
        }
        
        return C;
    }
    
    // Test case 1: All zeros - literal zero matrices
    static bool testAllZeros(MulMatTestRunner& runner) {
        const int M = 2, K = 32, N = 2;
        const int K_blocks = K / QK8_0;  // K_blocks = 1
        const int numBlocks = M * K_blocks;  // numBlocks = 2
        
        std::cout << "Creating literal zero test matrices:" << std::endl;
        std::cout << "A[2,32] = [[0,0,0,...,0], [0,0,0,...,0]]" << std::endl;
        std::cout << "B[32,2] = [[0,0], [0,0], [0,0], ..., [0,0]]" << std::endl;
        std::cout << "Expected C[2,2] = [[0,0], [0,0]]" << std::endl;
        
        // Create Q8_0 matrix A[2,32] with all zeros:
        // Row 0: all 0's (scale=0.0, values irrelevant) -> [0,0,0,...,0]
        // Row 1: all 0's (scale=0.0, values irrelevant) -> [0,0,0,...,0]
        std::vector<block_q8_0> A_blocks(numBlocks);
        
        // Block 0: Row 0 of A (32 zeros)
        A_blocks[0].d = TensorHelper::fp32_to_fp16(0.0f);  // Scale = 0.0
        for (int i = 0; i < QK8_0; i++) {
            A_blocks[0].qs[i] = 1;  // Value irrelevant when scale=0, dequantized = 0.0 * 1 = 0.0
        }
        
        // Block 1: Row 1 of A (32 zeros)
        A_blocks[1].d = TensorHelper::fp32_to_fp16(0.0f);  // Scale = 0.0
        for (int i = 0; i < QK8_0; i++) {
            A_blocks[1].qs[i] = 1;  // Value irrelevant when scale=0, dequantized = 0.0 * 1 = 0.0
        }
        
        // Create F32 matrix B[32,2] with all zeros:
        // B = [[0,0], [0,0], [0,0], ..., [0,0]]
        std::vector<float> B_data(K * N, 0.0f);  // All zeros
        
        // Expected result C[2,2] = A[2,32] × B[32,2]:
        // C[0,0] = A[0,:] · B[:,0] = sum_k(0 * 0) = 0.0
        // C[0,1] = A[0,:] · B[:,1] = sum_k(0 * 0) = 0.0
        // C[1,0] = A[1,:] · B[:,0] = sum_k(0 * 0) = 0.0
        // C[1,1] = A[1,:] · B[:,1] = sum_k(0 * 0) = 0.0
        std::vector<float> expected_C = {
            0.0f, 0.0f,  // Row 0: [0.0, 0.0]
            0.0f, 0.0f   // Row 1: [0.0, 0.0]
        };
        
        return runner.runTest("Literal Zeros Test", A_blocks, B_data, expected_C);
    }
    
    // Test case 2: All ones - literal ones matrices
    static bool testAllOnes(MulMatTestRunner& runner) {
        const int M = 2, K = 32, N = 2;
        const int K_blocks = K / QK8_0;  // K_blocks = 1
        const int numBlocks = M * K_blocks;  // numBlocks = 2
        
        std::cout << "Creating literal ones test matrices:" << std::endl;
        std::cout << "A[2,32] = [[1,1,1,...,1], [1,1,1,...,1]]" << std::endl;
        std::cout << "B[32,2] = [[1,1], [1,1], [1,1], ..., [1,1]]" << std::endl;
        std::cout << "Expected C[2,2] = [[32,32], [32,32]]" << std::endl;
        
        // Create Q8_0 matrix A[2,32] with all ones:
        // Row 0: all 1's (scale=1.0, values=1) -> [1,1,1,...,1]
        // Row 1: all 1's (scale=1.0, values=1) -> [1,1,1,...,1]
        std::vector<block_q8_0> A_blocks(numBlocks);
        
        // Block 0: Row 0 of A (32 ones)
        A_blocks[0].d = TensorHelper::fp32_to_fp16(1.0f);  // Scale = 1.0
        for (int i = 0; i < QK8_0; i++) {
            A_blocks[0].qs[i] = 1;  // Value = 1, so dequantized = 1.0 * 1 = 1.0
        }
        
        // Block 1: Row 1 of A (32 ones)
        A_blocks[1].d = TensorHelper::fp32_to_fp16(1.0f);  // Scale = 1.0
        for (int i = 0; i < QK8_0; i++) {
            A_blocks[1].qs[i] = 1;  // Value = 1, so dequantized = 1.0 * 1 = 1.0
        }
        
        // Create F32 matrix B[32,2] with all ones:
        // B = [[1,1], [1,1], [1,1], ..., [1,1]]
        std::vector<float> B_data(K * N, 1.0f);  // All ones
        
        // Expected result C[2,2] = A[2,32] × B[32,2]:
        // C[0,0] = A[0,:] · B[:,0] = sum_k(1 * 1) = 32*1 = 32.0
        // C[0,1] = A[0,:] · B[:,1] = sum_k(1 * 1) = 32*1 = 32.0
        // C[1,0] = A[1,:] · B[:,0] = sum_k(1 * 1) = 32*1 = 32.0
        // C[1,1] = A[1,:] · B[:,1] = sum_k(1 * 1) = 32*1 = 32.0
        std::vector<float> expected_C = {
            32.0f, 32.0f,  // Row 0: [32.0, 32.0]
            32.0f, 32.0f   // Row 1: [32.0, 32.0]
        };
        
        return runner.runTest("Literal Ones Test", A_blocks, B_data, expected_C);
    }
    
    // Test case 3: Simple literal test - crystal clear matrices
    static bool testLiterals(MulMatTestRunner& runner) {
        const int M = 2, K = 32, N = 2;
        const int K_blocks = K / QK8_0;  // K_blocks = 1 (since K=32)
        const int numBlocks = M * K_blocks;  // numBlocks = 2
        
        std::cout << "Creating literal test matrices:" << std::endl;
        std::cout << "A[2,32] = [[1,1,1,...,1], [2,2,2,...,2]]" << std::endl;
        std::cout << "B[32,2] = [[1,0], [0,0], [0,0], ..., [0,0]]" << std::endl;
        std::cout << "Expected C[2,2] = [[1,0], [2,0]]" << std::endl;
        
        // Create Q8_0 matrix A[2,32]:
        // Row 0: all 1's (scale=1.0, values=1) -> [1,1,1,...,1] (32 ones)
        // Row 1: all 2's (scale=1.0, values=2) -> [2,2,2,...,2] (32 twos)
        std::vector<block_q8_0> A_blocks(numBlocks);
        
        // Block 0: Row 0 of A (32 ones)
        A_blocks[0].d = TensorHelper::fp32_to_fp16(1.0f);  // Scale = 1.0
        for (int i = 0; i < QK8_0; i++) {
            A_blocks[0].qs[i] = 1;  // Value = 1, so dequantized = 1.0 * 1 = 1.0
        }
        
        // Block 1: Row 1 of A (32 twos) 
        A_blocks[1].d = TensorHelper::fp32_to_fp16(1.0f);  // Scale = 1.0
        for (int i = 0; i < QK8_0; i++) {
            A_blocks[1].qs[i] = 2;  // Value = 2, so dequantized = 1.0 * 2 = 2.0
        }
        
        // Create F32 matrix B[32,2]:
        // B = [[1,0], [0,0], [0,0], ..., [0,0]] (only B[0,0] = 1.0)
        std::vector<float> B_data(K * N, 0.0f);
        B_data[0 * N + 0] = 1.0f;  // B[0,0] = 1.0
        // All other B[k,n] = 0.0 (already initialized)
        
        std::vector<float> expected_C = {
            1.0f, 2.0f,  // Row 0: [1.0, 2.0]
            0.0f, 0.0f   // Row 1: [0.0, 0.0]
        };
        
        return runner.runTest("Literal Test", A_blocks, B_data, expected_C);
    }
    
    // Test case 4: Different scales - literal scale testing
    static bool testDifferentScales(MulMatTestRunner& runner) {
        const int M = 2, K = 32, N = 2;
        const int K_blocks = K / QK8_0;  // K_blocks = 1
        const int numBlocks = M * K_blocks;  // numBlocks = 2
        
        std::cout << "Creating literal different scales test matrices:" << std::endl;
        std::cout << "A[2,32] = [[1,1,1,...,1] (scale=2.0), [1,1,1,...,1] (scale=3.0)]" << std::endl;
        std::cout << "         = [[2,2,2,...,2], [3,3,3,...,3]]" << std::endl;
        std::cout << "B[32,2] = [[1,1], [1,1], [1,1], ..., [1,1]]" << std::endl;
        std::cout << "Expected C[2,2] = [[64,64], [96,96]]" << std::endl;
        
        // Create Q8_0 matrix A[2,32] with different scales:
        // Row 0: all 1's with scale=2.0 -> [2,2,2,...,2] (32 twos)
        // Row 1: all 1's with scale=3.0 -> [3,3,3,...,3] (32 threes)
        std::vector<block_q8_0> A_blocks(numBlocks);
        
        // Block 0: Row 0 of A (32 twos via scale)
        A_blocks[0].d = TensorHelper::fp32_to_fp16(2.0f);  // Scale = 2.0
        for (int i = 0; i < QK8_0; i++) {
            A_blocks[0].qs[i] = 1;  // Value = 1, so dequantized = 2.0 * 1 = 2.0
        }
        
        // Block 1: Row 1 of A (32 threes via scale)
        A_blocks[1].d = TensorHelper::fp32_to_fp16(3.0f);  // Scale = 3.0
        for (int i = 0; i < QK8_0; i++) {
            A_blocks[1].qs[i] = 1;  // Value = 1, so dequantized = 3.0 * 1 = 3.0
        }
        
        // Create F32 matrix B[32,2] with all ones:
        // B = [[1,1], [1,1], [1,1], ..., [1,1]]
        std::vector<float> B_data(K * N, 1.0f);  // All ones
        
        // Expected result C[2,2] = A[2,32] × B[32,2]:
        // C[0,0] = A[0,:] · B[:,0] = sum_k(2 * 1) = 32*2 = 64.0
        // C[0,1] = A[0,:] · B[:,1] = sum_k(2 * 1) = 32*2 = 64.0
        // C[1,0] = A[1,:] · B[:,0] = sum_k(3 * 1) = 32*3 = 96.0
        // C[1,1] = A[1,:] · B[:,1] = sum_k(3 * 1) = 32*3 = 96.0
        std::vector<float> expected_C = {
            64.0f, 96.0f,  // Row 0: [64.0, 64.0]
            64.0f, 96.0f   // Row 1: [96.0, 96.0]
        };
        
        return runner.runTest("Literal Scales Test", A_blocks, B_data, expected_C);
    }
    
    // Test case 5: Identity pattern - literal identity-like test  
    static bool testIdentity(MulMatTestRunner& runner) {
        const int M = 2, K = 32, N = 2;
        const int K_blocks = K / QK8_0;  // K_blocks = 1
        const int numBlocks = M * K_blocks;  // numBlocks = 2
        
        std::cout << "Creating literal identity-like test matrices:" << std::endl;
        std::cout << "A[2,32] = [[1,0,0,...,0], [0,1,0,...,0]]" << std::endl; 
        std::cout << "B[32,2] = [[5,6], [7,8], [0,0], ..., [0,0]]" << std::endl;
        std::cout << "Expected C[2,2] = [[5,6], [7,8]]" << std::endl;
        
        // Create Q8_0 matrix A[2,32] with identity-like pattern:
        // Row 0: [1,0,0,...,0] (32 elements, only first is 1)
        // Row 1: [0,1,0,...,0] (32 elements, only second is 1)
        std::vector<block_q8_0> A_blocks(numBlocks);
        
        // Block 0: Row 0 of A (1 at position 0, rest zeros)
        A_blocks[0].d = TensorHelper::fp32_to_fp16(1.0f);  // Scale = 1.0
        for (int i = 0; i < QK8_0; i++) {
            A_blocks[0].qs[i] = (i == 0) ? 1 : 0;  // Only first element = 1
        }
        
        // Block 1: Row 1 of A (1 at position 1, rest zeros)  
        A_blocks[1].d = TensorHelper::fp32_to_fp16(1.0f);  // Scale = 1.0
        for (int i = 0; i < QK8_0; i++) {
            A_blocks[1].qs[i] = (i == 1) ? 1 : 0;  // Only second element = 1
        }
        
        // Create F32 matrix B[32,2]:
        // Row 0: [5,6]
        // Row 1: [7,8] 
        // Rows 2-31: [0,0]
        std::vector<float> B_data(K * N, 0.0f);  // Initialize all zeros
        B_data[0 * K + 0] = 5.0f;  // B[0,0] = 5
        B_data[0 * K + 1] = 7.0f;  // B[0,1] = 6
        B_data[1 * K + 0] = 6.0f;  // B[1,0] = 7
        B_data[1 * K + 1] = 8.0f;  // B[1,1] = 8
        // All other B[k,n] = 0.0
        
        // Expected result C[2,2] = A[2,32] × B[32,2]:
        // C[0,0] = A[0,:] · B[:,0] = 1*5 + 0*7 + 0*0 + ... = 5.0
        // C[0,1] = A[0,:] · B[:,1] = 1*6 + 0*8 + 0*0 + ... = 6.0
        // C[1,0] = A[1,:] · B[:,0] = 0*5 + 1*7 + 0*0 + ... = 7.0
        // C[1,1] = A[1,:] · B[:,1] = 0*6 + 1*8 + 0*0 + ... = 8.0
        std::vector<float> expected_C = {
            5.0f, 7.0f,  // Row 0: [5.0, 6.0]
            6.0f, 8.0f   // Row 1: [7.0, 8.0]
        };
        
        return runner.runTest("Literal Identity Test", A_blocks, B_data, expected_C);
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

// Create device layer for hardware
std::shared_ptr<dev::IDeviceLayer> createDeviceLayer() {
    return dev::IDeviceLayer::createPcieDeviceLayer();
}

int main(int argc, char* argv[]) {
    try {
        std::cout << "\n=== MUL_MAT Q8_0 x F32 Kernel Test Suite ===" << std::endl;
        
        // Create test runner
        MulMatTestRunner runner;
        
        // Run test cases
        std::vector<bool> results;
        
        // Test 1: All zeros
        results.push_back(TestCases::testAllZeros(runner));
        
        // Test 2: All ones  
        results.push_back(TestCases::testAllOnes(runner));
        
        // Test 3: Clear literal test
        results.push_back(TestCases::testLiterals(runner));
        
        // Test 4: Different scales
        results.push_back(TestCases::testDifferentScales(runner));
        
        // Test 5: Identity pattern
        results.push_back(TestCases::testIdentity(runner));
        
        // Summary
        std::cout << "\n=== Test Summary ===" << std::endl;
        int passed = 0;
        int total = results.size();
        
        for (size_t i = 0; i < results.size(); i++) {
            if (results[i]) passed++;
        }
        
        std::cout << "Passed: " << passed << "/" << total << " tests" << std::endl;
        
        if (passed == total) {
            std::cout << "🎉 All tests PASSED!" << std::endl;
            return 0;
        } else {
            std::cout << "💥 Some tests FAILED!" << std::endl;
            return 1;
        }
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
}
