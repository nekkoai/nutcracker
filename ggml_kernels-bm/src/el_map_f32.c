//******************************************************************************
// Bare Metal Element-wise Map F32 Kernel
// Element-wise operations: dst[i] = src0[i] op src1[i]
// Supports: MUL, ADD (more operations to be added later)
//******************************************************************************

#include <stdint.h>
#include "ggml_tensor.h"
#include "common_utils.h"


// Block operation implementations
static inline void block_mul(float* dst_block, const float* src0_block, const float* src1_block, int elements) {
    for (int i = 0; i < elements; i++) {
        dst_block[i] = src0_block[i] * src1_block[i];
    }
}

static inline void block_add(float* dst_block, const float* src0_block, const float* src1_block, int elements) {
    for (int i = 0; i < elements; i++) {
        dst_block[i] = src0_block[i] + src1_block[i];
    }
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

// Main entry point for element-wise operations kernel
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
    
    // Get operation type for switch statement  
    enum ggml_op operation = dst->op;
    
    // Validate supported operations
    if (operation != GGML_OP_MUL && operation != GGML_OP_ADD) {
        return -1; // Unsupported operation
    }
    
    // Get tensor dimensions following GGML convention
    const int64_t ne0 = dst->ne[0], ne1 = dst->ne[1], ne2 = dst->ne[2], ne3 = dst->ne[3];
    const int64_t ne00 = src0->ne[0], ne01 = src0->ne[1], ne02 = src0->ne[2], ne03 = src0->ne[3];
    const int64_t ne10 = src1->ne[0], ne11 = src1->ne[1], ne12 = src1->ne[2], ne13 = src1->ne[3];
    
    // Get strides (in bytes)
    const size_t nb0 = dst->nb[0], nb1 = dst->nb[1], nb2 = dst->nb[2], nb3 = dst->nb[3];
    const size_t nb00 = src0->nb[0], nb01 = src0->nb[1], nb02 = src0->nb[2], nb03 = src0->nb[3];
    const size_t nb10 = src1->nb[0], nb11 = src1->nb[1], nb12 = src1->nb[2], nb13 = src1->nb[3];
    
    // Calculate total number of rows (flatten dimensions 1,2,3)
    const int64_t total_rows = ne1 * ne2 * ne3;
    
    // Distribute rows across threads
    int64_t rows_per_thread = total_rows / num_threads;
    if (rows_per_thread == 0) rows_per_thread = 1;
    
    int64_t start_row = thread_id * rows_per_thread;
    int64_t end_row = start_row + rows_per_thread;
    
    // Clamp end_row to actual number of rows
    if (end_row > total_rows) {
        end_row = total_rows;
    }
    
    // Thread should return if no work to do
    if (start_row >= total_rows) {
        return 0;
    }
    
    // Process rows assigned to this thread (following GGML CPU backend logic)
    for (int64_t ir = start_row; ir < end_row; ir++) {
        // Convert flat row index to 3D coordinates
        const int64_t i03 = ir / (ne2 * ne1);
        const int64_t i02 = (ir - i03 * ne2 * ne1) / ne1;
        const int64_t i01 = (ir - i03 * ne2 * ne1 - i02 * ne1);
        
        // Handle broadcasting: src1 coordinates with modulo
        const int64_t i13 = i03 % ne13;
        const int64_t i12 = i02 % ne12;
        const int64_t i11 = i01 % ne11;
        
        // Calculate base pointers for this row using stride-based addressing
        float* dst_ptr = (float*)((char*)dst_data + i03*nb3 + i02*nb2 + i01*nb1);
        const float* src0_ptr = (const float*)((const char*)src0_data + i03*nb03 + i02*nb02 + i01*nb01);
        const float* src1_ptr = (const float*)((const char*)src1_data + i13*nb13 + i12*nb12 + i11*nb11);
        
        // Broadcasting in dimension 0: src1 repeats across src0
        const int64_t nr0 = ne0 / ne10;  // How many times src1 is repeated in dimension 0
        
        for (int64_t r = 0; r < nr0; r++) {
            // Process ne10 elements at a time using block functions
            const float* src0_block = src0_ptr + r * ne10;
            float* dst_block = dst_ptr + r * ne10;
            
            // Process this block using switch statement
            switch (operation) {
                case GGML_OP_MUL:
                    block_mul(dst_block, src0_block, src1_ptr, (int)ne10);
                    break;
                case GGML_OP_ADD:
                    block_add(dst_block, src0_block, src1_ptr, (int)ne10);
                    break;
            }
        }
    }
    
    return 0;
}
