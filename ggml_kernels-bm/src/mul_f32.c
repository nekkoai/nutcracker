//******************************************************************************
// Bare Metal MUL F32 Kernel
// Element-wise multiplication: dst[i] = src0[i] * src1[i]
//******************************************************************************

#include <stdint.h>
#include "ggml_tensor.h"
#include "common_utils.h"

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

// Main entry point for MUL kernel
int entry_point(struct ggml_et_binary_params* params, void* env) {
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
    struct ggml_tensor* src1 = &params->src1;
    struct ggml_tensor* dst = &params->dst;
    
    // Validate tensor types
    if (src0->type != GGML_TYPE_F32 || src1->type != GGML_TYPE_F32 || dst->type != GGML_TYPE_F32) {
        return -1; // Unsupported type combination
    }
    
    // Get data pointers
    float* src0_data = (float*)src0->data;
    float* src1_data = (float*)src1->data;
    float* dst_data = (float*)dst->data;
    
    // Validate data pointers
    if (!src0_data || !src1_data || !dst_data) {
        return -1; // Null data pointer
    }
    
    // Get tensor dimensions
    const int64_t ne0 = dst->ne[0];  // Elements in dimension 0
    const int64_t ne1 = dst->ne[1];  // Elements in dimension 1  
    const int64_t ne2 = dst->ne[2];  // Elements in dimension 2
    const int64_t ne3 = dst->ne[3];  // Elements in dimension 3
    
    // Get dst strides (in bytes)
    const size_t nb0 = dst->nb[0], nb1 = dst->nb[1], nb2 = dst->nb[2], nb3 = dst->nb[3];
    
    // Get src0 dimensions and strides
    const int64_t ne00 = src0->ne[0], ne01 = src0->ne[1], ne02 = src0->ne[2], ne03 = src0->ne[3];
    const size_t nb00 = src0->nb[0], nb01 = src0->nb[1], nb02 = src0->nb[2], nb03 = src0->nb[3];
    
    // Get src1 dimensions and strides  
    const int64_t ne10 = src1->ne[0], ne11 = src1->ne[1], ne12 = src1->ne[2], ne13 = src1->ne[3];
    const size_t nb10 = src1->nb[0], nb11 = src1->nb[1], nb12 = src1->nb[2], nb13 = src1->nb[3];
    
    // Implement the same logic as CPU backend apply_binary_op
    // Iterate through all rows (flatten dimensions 1,2,3) with thread parallelization
    const int64_t nr = ne1 * ne2 * ne3;
    
    // Distribute rows across threads: each thread handles every num_threads-th row
    for (int64_t ir = thread_id; ir < nr; ir += num_threads) {
        // Convert flat index to 3D coordinates (following CPU backend)
        const int64_t i3 = ir / (ne2 * ne1);
        const int64_t i2 = (ir - i3 * ne2 * ne1) / ne1;
        const int64_t i1 = (ir - i3 * ne2 * ne1 - i2 * ne1);
        
        // Handle broadcasting: src1 coordinates with modulo
        const int64_t i13 = i3 % ne13;
        const int64_t i12 = i2 % ne12;
        const int64_t i11 = i1 % ne11;
        
        // Calculate base pointers for this row using stride-based addressing
        float* dst_ptr = (float*)((char*)dst_data + i3*nb3 + i2*nb2 + i1*nb1);
        const float* src0_ptr = (const float*)((const char*)src0_data + i3*nb03 + i2*nb02 + i1*nb01);
        const float* src1_ptr = (const float*)((const char*)src1_data + i13*nb13 + i12*nb12 + i11*nb11);
        
        // Element-wise multiplication for this row (dimension 0)
        // Handle broadcasting in dimension 0
        const int64_t nr0 = ne0 / ne10;  // How many times src1 is repeated
        
        for (int64_t r = 0; r < nr0; r++) {
            for (int64_t i0 = 0; i0 < ne10; i0++) {
                dst_ptr[r * ne10 + i0] = src0_ptr[r * ne10 + i0] * src1_ptr[i0];
            }
        }
    }
    
    return 0;
}
