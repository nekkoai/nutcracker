//******************************************************************************
// Bare Metal RMS Norm F32 Kernel
// Root Mean Square normalization: y[i] = x[i] / sqrt(mean(x^2) + eps)
//******************************************************************************

#include <stdint.h>
#include <string.h>
#include <assert.h>
#include "ggml_tensor.h"
#include "common_utils.h"
#include "math.h"

// RMS norm kernel parameters structure
struct ggml_et_rms_norm_params {
    struct ggml_tensor src0;  // F32 input tensor  
    struct ggml_tensor dst;   // F32 output tensor
    float eps;                // Epsilon parameter for numerical stability
};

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

// Main entry point for RMS norm kernel
int entry_point(struct ggml_et_rms_norm_params* params, void* env) {
    // Cast env to proper type
    kernel_environment_t* kernel_env = (kernel_environment_t*)env;
    
    // Validate environment pointer
    if (!kernel_env) {
        return -1;
    }
    
    // Get thread info using shire mask from environment
    int thread_id = get_relative_thread_id(kernel_env->shire_mask);
    int num_threads = get_num_threads(kernel_env->shire_mask);
    
    // Return early if this hart is not active
    if (thread_id < 0) {
        return 0;
    }
    
    // Basic safety check on params
    if (params == 0 || ((uint64_t)params & 0x7) != 0) {
        return -1; // Invalid pointer
    }
    
    // Extract tensor references
    struct ggml_tensor* src0 = &params->src0;
    struct ggml_tensor* dst = &params->dst;
    float eps = params->eps;
    
    // Validate tensor types (F32 only)
    if (src0->type != GGML_TYPE_F32 || dst->type != GGML_TYPE_F32) {
        return -1; // Unsupported type combination
    }
    
    // Get data pointers
    float* src0_data = (float*)src0->data;
    float* dst_data = (float*)dst->data;
    
    // Validate data pointers
    if (!src0_data || !dst_data) {
        return -1; // Null data pointer
    }
    
    // Validate epsilon (should be non-negative)
    if (eps < 0.0f) {
        return -1; // Invalid epsilon
    }
    
    // Get tensor dimensions (using dst as reference, src0 should match)
    const int64_t ne0 = dst->ne[0];  // Inner dimension (row size)
    const int64_t ne1 = dst->ne[1];  // Dimension 1
    const int64_t ne2 = dst->ne[2];  // Dimension 2
    const int64_t ne3 = dst->ne[3];  // Dimension 3
    
    // Get dst strides (in bytes)
    const size_t nb0 = dst->nb[0], nb1 = dst->nb[1], nb2 = dst->nb[2], nb3 = dst->nb[3];
    
    // Get src0 strides (in bytes)
    const size_t nb00 = src0->nb[0], nb01 = src0->nb[1], nb02 = src0->nb[2], nb03 = src0->nb[3];
    
    // Verify that src0 and dst have same shape (required for RMS norm)
    if (src0->ne[0] != ne0 || src0->ne[1] != ne1 || src0->ne[2] != ne2 || src0->ne[3] != ne3) {
        return -1; // Shape mismatch
    }
    
    // Calculate total number of rows to process (flatten outer dimensions)
    const int64_t nr = ne1 * ne2 * ne3;
    
    // Cache-line-aware parallel processing
    // Each row contains ne0 elements, ensure each thread gets complete cache lines
    const int64_t elements_per_cacheline = 16;  // 64 bytes / 4 bytes per float
    const int64_t total_elements = nr * ne0;
    const int64_t total_cachelines = (total_elements + elements_per_cacheline - 1) / elements_per_cacheline;
    
    // Distribute cache lines across threads
    int64_t cachelines_per_thread = total_cachelines / num_threads;
    if (cachelines_per_thread == 0) cachelines_per_thread = 1;
    
    int64_t start_cacheline = thread_id * cachelines_per_thread;
    int64_t end_cacheline = start_cacheline + cachelines_per_thread;
    
    // Clamp end_cacheline to actual number of cache lines
    if (end_cacheline > total_cachelines) {
        end_cacheline = total_cachelines;
    }
    
    // Thread should return if no work to do
    if (start_cacheline >= total_cachelines) {
        return 0;
    }
    
    // Process cache lines assigned to this thread
    for (int64_t cl = start_cacheline; cl < end_cacheline; cl++) {
        // Map cache line back to row coordinates
        int64_t global_element_start = cl * elements_per_cacheline;
        int64_t row_start = global_element_start / ne0;
        int64_t element_offset_in_row = global_element_start % ne0;
        
        // Skip if we're past the end of data
        if (global_element_start >= total_elements) break;
        
        // Process complete rows that this cache line spans
        for (int64_t ir = row_start; ir < nr && (ir * ne0) < (global_element_start + elements_per_cacheline); ir++) {
            // Only process each row once (by the thread that owns its first cache line)
            if (ir * ne0 < global_element_start) continue;
            
            // Convert flat index to 3D coordinates
            const int64_t i3 = ir / (ne2 * ne1);
            const int64_t i2 = (ir - i3 * ne2 * ne1) / ne1;
            const int64_t i1 = (ir - i3 * ne2 * ne1 - i2 * ne1);
            
            // Calculate base pointers for this row using stride-based addressing
            const float* src_ptr = (const float*)((const char*)src0_data + i3*nb03 + i2*nb02 + i1*nb01);
            float* dst_ptr = (float*)((char*)dst_data + i3*nb3 + i2*nb2 + i1*nb1);
            
            // Step 1: Compute sum of squares for this row using 8-wide vectors
            float sum = 0.0f;
            float count = 0.0f;
            
            // Process 8 elements at a time using vector instructions
            int32_t vec_end = (int32_t)((ne0 / 8) * 8);
            if (vec_end > 0) {
                float acc_vec[8] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
                
                for (int32_t i0 = 0; i0 < vec_end; i0 += 8) {
                    // Use vector operations to compute x*x and accumulate
                    __asm__ volatile(
                        "flw.ps f10, %[acc]\n"              // Load current accumulator (8 floats)
                        "flw.ps f11, %[x_vec]\n"            // Load 8 input values
                        "fmadd.ps f10, f11, f11, f10\n"     // acc += x * x (fused multiply-add)
                        "fsw.ps f10, %[result]\n"           // Store back to accumulator
                        
                        : [result] "=m"(*(float(*)[8])acc_vec)
                        : [acc] "m"(*(const float(*)[8])acc_vec),
                          [x_vec] "m"(*(const float(*)[8])&src_ptr[i0])
                        : "f10", "f11"
                    );
                }
                
                // Sum the 8 accumulated values
                for (int i = 0; i < 8; i++) {
                    sum += acc_vec[i];
                }
                count += vec_end;
            }
            
            // Handle remaining elements (< 8) with scalar operations
            for (int32_t i0 = vec_end; i0 < (int32_t)ne0; i0++) {
                const float x = src_ptr[i0];
                sum += x * x;
                count += 1.0f;
            }
            
            // Step 2: Compute mean of squares and scale factor
            const float mean = et_fdiv(sum, count);
            const float scale = powf(mean + eps, -0.5f);
            
            // Numerical stability check
            if (!(scale > 0.0f)) {
                return -1; // Invalid scale factor
            }
            
            // Step 3: Apply scaling using 8-wide vectors
            // This approach works for both in-place and regular operations
            
            // Process 8 elements at a time using vector multiplication
            for (int32_t i0 = 0; i0 < vec_end; i0 += 8) {
                // Use vector operations to scale 8 elements at once
                __asm__ volatile(
                    "flw.ps f12, %[x_vec]\n"            // Load 8 input values
                    "fbc.ps f13, %[scale_ptr]\n"        // Broadcast scale to all 8 elements
                    "fmul.ps f14, f12, f13\n"           // x * scale (8-wide)
                    "fsw.ps f14, %[result]\n"           // Store 8 scaled results
                    
                    : [result] "=m"(*(float(*)[8])&dst_ptr[i0])
                    : [x_vec] "m"(*(const float(*)[8])&src_ptr[i0]),
                      [scale_ptr] "m"(scale)
                    : "f12", "f13", "f14"
                );
            }
            
            // Handle remaining elements (< 8) with scalar operations
            for (int32_t i0 = vec_end; i0 < (int32_t)ne0; i0++) {
                dst_ptr[i0] = src_ptr[i0] * scale;
            }
        }
    }
    
    return 0;
}