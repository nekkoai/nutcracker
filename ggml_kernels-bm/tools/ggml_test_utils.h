//******************************************************************************
// GGML Test Utilities for Bare Metal Kernel Testing
// Shared structures and helper functions for kernel launchers
//******************************************************************************

#ifndef GGML_TEST_UTILS_H
#define GGML_TEST_UTILS_H

#include <cstdint>
#include <vector>
#include <cstring>
#include <iostream>
#include <iomanip>

// Re-use the same tensor definitions as the kernel
#define GGML_MAX_DIMS 4
#define GGML_MAX_SRC 10
#define GGML_MAX_NAME 64
#define GGML_MAX_OP_PARAMS 64

// Data types supported by GGML (subset)
enum ggml_type {
    GGML_TYPE_F32     = 0,
    GGML_TYPE_F16     = 1, 
    GGML_TYPE_Q8_0    = 8,
};

// Operations (subset)
enum ggml_op {
    GGML_OP_NONE = 0,
    GGML_OP_MUL,
    GGML_OP_MUL_MAT,
};

// Forward declarations
struct ggml_backend_buffer;

// Main tensor structure - simplified version for testing
struct ggml_tensor {
    enum ggml_type type;                          // Data type
    struct ggml_backend_buffer * buffer;          // Memory buffer (unused in our tests)

    int64_t ne[GGML_MAX_DIMS];                   // Number of elements in each dimension
    size_t  nb[GGML_MAX_DIMS];                   // Stride in bytes for each dimension

    // Compute data
    enum ggml_op op;                              // Operation type
    int32_t op_params[GGML_MAX_OP_PARAMS / sizeof(int32_t)]; // Operation parameters
    int32_t flags;                                // Tensor flags

    struct ggml_tensor * src[GGML_MAX_SRC];       // Source tensors

    // View data
    struct ggml_tensor * view_src;                // Source tensor for views
    size_t               view_offs;               // Offset for views

    void * data;                                  // Pointer to tensor data

    char name[GGML_MAX_NAME];                     // Tensor name

    void * extra;                                 // Extra data (backend-specific)

    char padding[8];                              // Padding for alignment
};

// Binary operation parameters (for MUL, MUL_MAT, etc.)
struct ggml_et_binary_params {
    struct ggml_tensor src0;
    struct ggml_tensor src1; 
    struct ggml_tensor dst;
};

// Q8_0 block structure - matches kernel definition
#define QK8_0 32
typedef struct {
    uint16_t d;           // delta (scale factor) as fp16 - 2 bytes
    int8_t qs[QK8_0];     // quantized values - 32 bytes
} block_q8_0;

// Helper functions for tensor creation and manipulation
class TensorHelper {
public:
    // Create a zero-initialized F32 tensor
    static ggml_tensor createF32Tensor(int64_t ne0, int64_t ne1 = 1, int64_t ne2 = 1, int64_t ne3 = 1) {
        ggml_tensor tensor{};
        tensor.type = GGML_TYPE_F32;
        tensor.buffer = nullptr;
        
        tensor.ne[0] = ne0;
        tensor.ne[1] = ne1;
        tensor.ne[2] = ne2; 
        tensor.ne[3] = ne3;
        
        // Calculate strides (in bytes)
        tensor.nb[0] = sizeof(float);                          // 4 bytes per element
        tensor.nb[1] = tensor.nb[0] * tensor.ne[0];           // bytes per row
        tensor.nb[2] = tensor.nb[1] * tensor.ne[1];           // bytes per 2D slice
        tensor.nb[3] = tensor.nb[2] * tensor.ne[2];           // bytes per 3D volume
        
        tensor.op = GGML_OP_NONE;
        tensor.flags = 0;
        
        // Zero other fields
        for (int i = 0; i < GGML_MAX_SRC; i++) tensor.src[i] = nullptr;
        tensor.view_src = nullptr;
        tensor.view_offs = 0;
        tensor.data = nullptr;
        tensor.extra = nullptr;
        memset(tensor.name, 0, GGML_MAX_NAME);
        memset(tensor.padding, 0, 8);
        
        return tensor;
    }
    
    // Create a Q8_0 tensor  
    static ggml_tensor createQ8_0Tensor(int64_t ne0, int64_t ne1 = 1, int64_t ne2 = 1, int64_t ne3 = 1) {
        ggml_tensor tensor{};
        tensor.type = GGML_TYPE_Q8_0;
        tensor.buffer = nullptr;
        
        tensor.ne[0] = ne0;
        tensor.ne[1] = ne1;
        tensor.ne[2] = ne2;
        tensor.ne[3] = ne3;
        
        // Calculate strides for Q8_0 (follows GGML convention)
        tensor.nb[0] = sizeof(block_q8_0);                     // bytes per block (34 bytes)
        tensor.nb[1] = tensor.nb[0] * (tensor.ne[0] / QK8_0); // bytes per row
        tensor.nb[2] = tensor.nb[1] * tensor.ne[1];           // bytes per 2D slice
        tensor.nb[3] = tensor.nb[2] * tensor.ne[2];           // bytes per 3D volume
        
        tensor.op = GGML_OP_NONE;
        tensor.flags = 0;
        
        // Zero other fields
        for (int i = 0; i < GGML_MAX_SRC; i++) tensor.src[i] = nullptr;
        tensor.view_src = nullptr;
        tensor.view_offs = 0;
        tensor.data = nullptr;
        tensor.extra = nullptr;
        memset(tensor.name, 0, GGML_MAX_NAME);
        memset(tensor.padding, 0, 8);
        
        return tensor;
    }
    
    // Calculate total number of elements in tensor
    static size_t getNumElements(const ggml_tensor& tensor) {
        return tensor.ne[0] * tensor.ne[1] * tensor.ne[2] * tensor.ne[3];
    }
    
    // Calculate total data size in bytes
    static size_t getDataSize(const ggml_tensor& tensor) {
        if (tensor.type == GGML_TYPE_F32) {
            return getNumElements(tensor) * sizeof(float);
        } else if (tensor.type == GGML_TYPE_Q8_0) {
            // Size in blocks * 34 bytes per block
            size_t numBlocks = (tensor.ne[0] / QK8_0) * tensor.ne[1] * tensor.ne[2] * tensor.ne[3];
            return numBlocks * sizeof(block_q8_0);
        }
        return 0;
    }
    
    // Print tensor info
    static void printTensorInfo(const ggml_tensor& tensor, const std::string& name) {
        std::cout << name << ": ";
        std::cout << "type=" << (tensor.type == GGML_TYPE_F32 ? "f32" : 
                                tensor.type == GGML_TYPE_Q8_0 ? "q8_0" : "unknown");
        std::cout << " shape=[" << tensor.ne[0] << "," << tensor.ne[1] 
                  << "," << tensor.ne[2] << "," << tensor.ne[3] << "]";
        std::cout << " strides=[" << tensor.nb[0] << "," << tensor.nb[1] 
                  << "," << tensor.nb[2] << "," << tensor.nb[3] << "]";
        std::cout << " size=" << getDataSize(tensor) << " bytes" << std::endl;
    }
    
    // Simple fp16 to fp32 conversion (matches kernel implementation)
    static float fp16_to_fp32(uint16_t h) {
        uint32_t sign = (h & 0x8000) << 16;
        int32_t exp = (h & 0x7C00);
        uint32_t mantissa = (h & 0x03FF);
        
        if (exp == 0) {
            if (mantissa == 0) {
                return *(float*)&sign; // Return signed zero
            }
            // Convert subnormal
            exp = 0x38800000; // 2^-14 in fp32
            mantissa <<= 13;
            while ((mantissa & 0x00800000) == 0) {
                mantissa <<= 1;
                exp -= 0x00800000;
            }
            mantissa &= 0x007FFFFF;
            uint32_t result = sign | exp | mantissa;
            return *(float*)&result;
        } else if (exp == 0x7C00) {
            // Infinity or NaN
            uint32_t result = sign | 0x7F800000 | (mantissa << 13);
            return *(float*)&result;
        } else {
            // Normal number
            exp = ((exp >> 10) - 15 + 127) << 23; // Convert exponent
            mantissa <<= 13;
            uint32_t result = sign | exp | mantissa;
            return *(float*)&result;
        }
    }
    
    // Simple fp32 to fp16 conversion
    static uint16_t fp32_to_fp16(float f) {
        union { float f; uint32_t i; } u = { f };
        uint32_t i = u.i;
        uint32_t sign = (i & 0x80000000) >> 16;
        int32_t exp = ((i & 0x7F800000) >> 23) - 127 + 15;
        uint32_t mantissa = (i & 0x007FFFFF) >> 13;
        
        if (exp <= 0) {
            // Zero or underflow
            return sign;
        } else if (exp >= 31) {
            // Infinity or overflow
            return sign | 0x7C00;
        } else {
            // Normal number
            return sign | (exp << 10) | mantissa;
        }
    }
    
    // Print first few elements of F32 tensor
    static void printF32Data(const ggml_tensor& tensor, int maxElements = 16) {
        if (tensor.type != GGML_TYPE_F32 || !tensor.data) return;
        
        const float* data = (const float*)tensor.data;
        size_t numElements = std::min(static_cast<size_t>(maxElements), getNumElements(tensor));
        
        std::cout << "F32 data: [";
        for (size_t i = 0; i < numElements; i++) {
            if (i > 0) std::cout << ", ";
            std::cout << std::fixed << std::setprecision(6) << data[i];
        }
        if (numElements < getNumElements(tensor)) {
            std::cout << ", ...";
        }
        std::cout << "]" << std::endl;
    }
    
    // Print first few blocks of Q8_0 tensor
    static void printQ8_0Data(const ggml_tensor& tensor, int maxBlocks = 4) {
        if (tensor.type != GGML_TYPE_Q8_0 || !tensor.data) return;
        
        const block_q8_0* blocks = (const block_q8_0*)tensor.data;
        size_t numBlocks = std::min(static_cast<size_t>(maxBlocks), 
                                   static_cast<size_t>(((tensor.ne[0] + QK8_0 - 1) / QK8_0) * tensor.ne[1] * tensor.ne[2] * tensor.ne[3]));
        
        for (size_t b = 0; b < numBlocks; b++) {
            float scale = fp16_to_fp32(blocks[b].d);
            std::cout << "Q8_0 block[" << b << "]: scale=" << scale << " values=[";
            for (int i = 0; i < QK8_0 && i < 8; i++) { // Show first 8 values
                if (i > 0) std::cout << ", ";
                std::cout << (int)blocks[b].qs[i];
            }
            std::cout << "...]" << std::endl;
        }
    }
};

#endif // GGML_TEST_UTILS_H
