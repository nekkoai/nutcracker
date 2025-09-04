//******************************************************************************
// Bare Metal MUL_MAT Q8_0 x F32 Kernel
// Matrix multiplication: C[M,N] = A[M,K] * B[K,N] where A is q8_0, B and C are f32
//******************************************************************************

#include <stdint.h>
#include "ggml_tensor.h"
#include "common_utils.h"

// TODO: refactor out quants utils like in ggml
// Q8_0 quantization constants
#define QK8_0 32  // 32 values per quantized block

// Q8_0 block structure - matches GGML definition
typedef struct {
    uint16_t d;           // delta (scale factor) as fp16 - 2 bytes
    int8_t qs[QK8_0];     // quantized values - 32 bytes
} block_q8_0;

// Simple fp16 conversion utilities (basic implementation)
static inline float fp16_to_fp32(uint16_t h) {
    // Extract sign, exponent, mantissa
    uint32_t sign = (h & 0x8000) << 16;
    int32_t exp = (h & 0x7C00);
    uint32_t mantissa = (h & 0x03FF);
    
    if (exp == 0) {
        // Subnormal or zero
        if (mantissa == 0) {
            return *(float*)&sign; // Return signed zero
        }
        // Convert subnormal
        exp = 0x38800000; // 2^-14 in fp32
        mantissa <<= 13;
        // Normalize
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

// Compute dot product between dequantized q8_0 block and f32 column vector
// Vectorized: processes 8 elements at a time using ET vector instructions
static inline float compute_block_dot_product(const block_q8_0* a_block, const float* b_col_start) {
    const float scale = fp16_to_fp32(a_block->d);
    
    float acc_vec[8] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}; // Accumulator vector
    
    // Process 32 elements in 4 chunks of 8 elements each
    for (int chunk = 0; chunk < 4; chunk++) {
        int offset = chunk * 8;
        
        // Vectorized int8→float conversion + multiply-accumulate
        // Using gather pattern for byte loading and vector conversion
        static const int32_t gather_pattern[8] = {0, 1, 2, 3, 4, 5, 6, 7};
        
        __asm__ volatile(
            "flw.ps f10, %[acc]\n"                   // Load current accumulator (8 floats)
            "flw.ps f31, %[gather]\n"                // Load gather pattern into f31
            "fgb.ps f11, f31(%[a_ptr])\n"            // Gather 8 int8 bytes from A using pattern
            "fcvt.ps.pw f11, f11\n"                  // Convert int8 vector to float vector
            "flw.ps f12, %[b_vec]\n"                 // Load 8 B values (floats)
            "fmadd.ps f10, f11, f12, f10\n"          // acc += a_vec * b_vec (8-wide)
            "fsw.ps f10, %[result]\n"                // Store back to accumulator
            
            : [result] "=m"(*(float(*)[8])acc_vec)
            : [acc] "m"(*(const float(*)[8])acc_vec),
              [a_ptr] "r"(&a_block->qs[offset]),
              [b_vec] "m"(*(const float(*)[8])&b_col_start[offset]),
              [gather] "m"(*(const int32_t(*)[8])gather_pattern)
            : "f10", "f11", "f12", "f31"
        );
    }
    
    // Horizontal sum: reduce 8 accumulator elements to single scalar
    float final_sum = 0.0f;
    for (int i = 0; i < 8; i++) {
        final_sum += acc_vec[i];
    }
    
    return final_sum * scale;
}

// Assembly startup trampoline
__asm__(
    ".section .text.init, \"ax\", @progbits\n"
    ".global _start\n"
    "_start:\n"
    "    # initialize global pointer\n"
    ".option push\n"
    ".option norelax\n"
    "    la    gp, __global_pointer$\n"
    ".option pop\n"
    "    # Firmware sets stack pointer before launch\n"
    "    # bss not allowed, no init\n"
    "    call  entry_point\n"
    "    li    a2, 0\n"  // KERNEL_RETURN_SUCCESS (0)
    "    mv    a1, a0\n"
    "    li    a0, 8\n"  // SYSCALL_RETURN_FROM_KERNEL (8)
    "    ecall\n"
);

// Main entry point for MUL_MAT Q8_0 x F32 kernel
int entry_point(struct ggml_et_binary_params* params, void* env) {
    // Cast env to proper type
    kernel_environment_t* kernel_env = (kernel_environment_t*)env;
    
    // Validate environment pointer
    if (!kernel_env) {
        return -1;
    }
    
    // Get thread coordination info for B row-based parallelization
    int thread_id = get_relative_thread_id(kernel_env->shire_mask);
    int num_threads = get_num_threads(kernel_env->shire_mask);

    // Handle invalid thread ID
    if (thread_id < 0) {
        return -1;
    }
    
    // Basic safety check on params
    if (params == 0 || ((uint64_t)params & 0x7) != 0) {
        return -1; // Invalid pointer
    }
    
    // Extract tensor references
    struct ggml_tensor* src0 = &params->src0; // Weight matrix A (q8_0)
    struct ggml_tensor* src1 = &params->src1; // Activation matrix B (f32)
    struct ggml_tensor* dst = &params->dst;   // Output matrix C (f32)
    
    // Validate tensor types - expect q8_0 × f32 → f32
    if (src0->type != GGML_TYPE_Q8_0 || src1->type != GGML_TYPE_F32 || dst->type != GGML_TYPE_F32) {
        return -1; // Unsupported type combination
    }
    
    // Get data pointers
    const block_q8_0* src0_data = (const block_q8_0*)src0->data;  // Q8_0 weight blocks
    const float* src1_data = (const float*)src1->data;           // F32 activations
    float* dst_data = (float*)dst->data;                         // F32 output
    
    // Validate data pointers
    if (!src0_data || !src1_data || !dst_data) {
        return -1; // Null data pointer
    }
    
    // Get matrix dimensions
    // src0 (A): [K, M] in q8_0 format
    // src1 (B): [K, N] in f32 format  
    // dst (C):  [M, N] in f32 format
    const int64_t M = src0->ne[1];  // Rows in weight matrix (output features)
    const int64_t K = src0->ne[0];  // Cols in weight matrix / Rows in activation (hidden dim)  
    const int64_t N = src1->ne[1];  // Cols in activation matrix (sequence length)

    // TODO: We ignore higher dimensions and only multiply 2D tensors!
    
    // Verify K dimension alignment for Q8_0 (must be multiple of 32)
    if (K % QK8_0 != 0) {
        return -1; // K dimension not aligned to Q8_0 block size
    }
    
    const int64_t K_blocks = K / QK8_0;  // Number of Q8_0 blocks per row
    
    // Calculate B column range for this thread (B row-based parallelization)
    // Each column generates M floats, ensure cache line alignment (64 bytes = 16 floats)
    const int64_t CACHE_LINE_FLOATS = 16;  // 64 bytes / 4 bytes per float
    int64_t cols_per_thread = N / num_threads;
    if (cols_per_thread == 0) cols_per_thread = 1;
    
    // Ensure each thread processes enough elements to fill at least one cache line
    int64_t min_cols_for_cache_line = (CACHE_LINE_FLOATS + M - 1) / M;  // Ceiling division
    if (cols_per_thread < min_cols_for_cache_line) {
        cols_per_thread = min_cols_for_cache_line;
    }
    
    int64_t start_col = thread_id * cols_per_thread;
    int64_t end_col = start_col + cols_per_thread;
    
    // Thread should return if no work to do
    if (start_col >= N) {
        return 0;
    }
    
    // Clamp end_col to matrix boundary
    if (end_col > N) {
        end_col = N;
    }
    
    // B row-based parallel matrix multiplication
    // Each thread processes a subset of B columns, iterating through all A rows
    for (int64_t n = start_col; n < end_col; n++) {        // B columns assigned to this thread
        for (int64_t m = 0; m < M; m++) {                  // All A rows (sequential dst writes)
            // Get pointer to m-th row of weight matrix A (q8_0 blocks) 
            const block_q8_0* a_row = (const block_q8_0*)((const char*)src0_data + m * src0->nb[1]);
            
            float sum = 0.0f;
            
            // Dot product of A[m,:] with B[:,n]
            for (int64_t kb = 0; kb < K_blocks; kb++) {
                // Get pointer to start of column n at row kb*32 in B
                const float* b_col_start = (const float*)((const char*)src1_data + 
                                                         (kb * QK8_0) * src1->nb[0] + n * src1->nb[1]);
                
                // Compute dot product between Q8_0 block and f32 column slice
                sum += compute_block_dot_product(&a_row[kb], b_col_start);
            }
            
            // Store result with sequential access (stride = nb[0] = 4 bytes)
            float* c_element = (float*)((char*)dst_data + m * dst->nb[0] + n * dst->nb[1]);
            *c_element = sum;
        }
    }
    
    return 0;
}
