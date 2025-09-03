//******************************************************************************
// Bare Metal ROPE (Rotary Position Encoding) Kernel
// Applies rotary position encoding: f32[head_dim, heads, seq_len] × i32 → f32[head_dim, heads, seq_len]
//******************************************************************************

#include <stdint.h>
#include "ggml_tensor.h"
#include "common_utils.h"

// Simple float division implementation (since we build with -nostdlib)
static inline float et_fdiv(float a, float b) {
    float d;
    unsigned long temp;
    
    __asm__ volatile (
        "mova.x.m  %[temp]              \n\t"
        "mov.m.x   m0, x0, 1            \n\t"
        "frcp.ps   %[d], %[b]           \n\t"
        "fmul.s    %[d], %[d], %[a]     \n\t"
        "mova.m.x  %[temp]              \n\t"
        : [temp] "=&r"(temp), [d] "=&f"(d)
        : [a] "f"(a), [b] "f"(b)
    );
    
    return d;
}

// ROPE constants (matching GGML definitions)
#define GGML_ROPE_TYPE_NEOX 2
#define CACHE_LINE_SIZE_F32 16

// ROPE operation parameters structure (matches ggml-et-ops.h)
typedef struct {
    int32_t n_past;
    int32_t n_dims;        // Number of dimensions to apply ROPE to (must be even)
    int32_t mode;          // ROPE mode (0=normal, 2=neox)
    int32_t n_ctx;
    int32_t n_ctx_orig;
    float   freq_base;     // Base frequency (usually 10000.0f)
    float   freq_scale;    // Frequency scaling factor
    float   ext_factor;    // Extension factor for YaRN
    float   attn_factor;   // Attention factor for YaRN
    float   beta_fast;     // Fast beta for YaRN
    float   beta_slow;     // Slow beta for YaRN
    int32_t sections[4];   // Sections for multi-modal ROPE
} rope_params_t;

// ROPE kernel parameters structure (matches ggml_et_rope_params)
struct ggml_et_rope_params {
    struct ggml_tensor src0;  // F32 input tensor
    struct ggml_tensor src1;  // I32 position tensor  
    struct ggml_tensor src2;  // F32 frequency factors (optional)
    struct ggml_tensor dst;   // F32 output tensor
    rope_params_t rope_params;
};

// Simple Taylor series approximations for sin and cos
// These use only basic arithmetic operations supported by ET hardware
static inline float et_sinf(float x) {
    // Normalize to [-pi, pi] range first
    const float pi = 3.14159265f;
    const float two_pi = 6.28318531f;
    
    // Simple range reduction (not perfect but good enough for ROPE)
    while (x > pi) x -= two_pi;
    while (x < -pi) x += two_pi;
    
    // Taylor series: sin(x) = x - x^3/3! + x^5/5! - x^7/7! + ...
    const float x2 = x * x;
    const float x3 = x2 * x;
    const float x5 = x3 * x2;
    const float x7 = x5 * x2;
    
    return x - (x3 * et_fdiv(1.0f, 6.0f)) + (x5 * et_fdiv(1.0f, 120.0f)) - (x7 * et_fdiv(1.0f, 5040.0f));
}

static inline float et_cosf(float x) {
    // Normalize to [-pi, pi] range first  
    const float pi = 3.14159265f;
    const float two_pi = 6.28318531f;
    
    // Simple range reduction (not perfect but good enough for ROPE)
    while (x > pi) x -= two_pi;
    while (x < -pi) x += two_pi;
    
    // Taylor series: cos(x) = 1 - x^2/2! + x^4/4! - x^6/6! + ...
    const float x2 = x * x;
    const float x4 = x2 * x2;
    const float x6 = x4 * x2;
    
    return 1.0f - (x2 * et_fdiv(1.0f, 2.0f)) + (x4 * et_fdiv(1.0f, 24.0f)) - (x6 * et_fdiv(1.0f, 720.0f));
}

// Fast power function using ET hardware vector instructions
// Implements pow(base, exp) = exp(exp * ln(base)) using FLOG.PS and FEXP.PS
static inline float fast_powf(float base, float exp) {
    // Use ET hardware instructions following DNN library pattern:
    // pow(base, exp) = exp(exp * ln(base))
    float result;
    unsigned long temp;
    
    __asm__ volatile (
        "mova.x.m  %[temp]              \n\t"  // Save current mask state
        "mov.m.x   m0, x0, 1            \n\t"  // Set mask register m0 to enable element 0
        "flog.ps %[result], %[base]     \n\t"  // result = ln(base)
        "fmul.s %[result], %[result], %[exp]\n\t"  // result = ln(base) * exp
        "fexp.ps %[result], %[result]   \n\t"  // result = exp(ln(base) * exp) = base^exp
        "mova.m.x  %[temp]              \n\t"  // Restore mask state
        : [temp] "=&r"(temp), [result] "=&f"(result)
        : [base] "f"(base), [exp] "f"(exp)
    );
    return result;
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

// Main entry point for ROPE kernel
int entry_point(struct ggml_et_rope_params* params, void* env) {
    // Cast env to proper type
    kernel_environment_t* kernel_env = (kernel_environment_t*)env;
    
    // Validate environment pointer
    if (!kernel_env) {
        return -1;
    }
    
    // Get thread coordination info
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
    struct ggml_tensor* src0 = &params->src0; // F32 input tensor [head_dim, heads, seq_len, batch]
    struct ggml_tensor* src1 = &params->src1; // I32 position tensor [seq_len] 
    struct ggml_tensor* src2 = &params->src2; // F32 frequency factors (optional)
    struct ggml_tensor* dst = &params->dst;   // F32 output tensor [head_dim, heads, seq_len, batch]

    // Validate tensor types - expect f32 × i32 → f32
    if (src0->type != GGML_TYPE_F32 || src1->type != GGML_TYPE_I32 || dst->type != GGML_TYPE_F32) {
        return -1; // Unsupported type combination
    }
    
    // Get data pointers
    const float* src0_data = (const float*)src0->data;    // F32 input activations
    const int32_t* src1_data = (const int32_t*)src1->data; // I32 positions
    const float* freq_factors = NULL;                      // Optional frequency factors
    if (src2 && src2->data) {
        freq_factors = (const float*)src2->data;
    }
    float* dst_data = (float*)dst->data;                  // F32 output
    
    // Validate data pointers
    if (!src0_data || !src1_data || !dst_data) {
        return -1; // Null data pointer
    }
    
    // Get tensor dimensions
    // src0: [head_dim, heads, seq_len, batch] 
    // src1: [seq_len] (positions)
    // dst:  [head_dim, heads, seq_len, batch]
    const int64_t head_dim = src0->ne[0];   // Head dimension (e.g., 128)
    const int64_t heads = src0->ne[1];      // Number of heads (e.g., 32 for Q, 8 for K/V)
    const int64_t seq_len = src0->ne[2];    // Sequence length (e.g., 512)
    const int64_t batch = src0->ne[3];      // Batch size
    
    // Extract ROPE parameters from params structure
    const rope_params_t* rope_params = &params->rope_params;
    const int32_t n_dims = rope_params->n_dims;           // Dimensions to apply ROPE to
    const float freq_base = rope_params->freq_base;       // Base frequency (10000.0)
    const float freq_scale = rope_params->freq_scale;     // Frequency scaling
    const int32_t mode = rope_params->mode;               // ROPE mode
    
    // Validate ROPE dimensions
    if (n_dims <= 0 || n_dims > head_dim || n_dims % 2 != 0) {
        return -1; // Invalid ROPE dimensions
    }
    
    // Cache-line-aware parallel processing
    const int64_t elements_per_cacheline = 16;  // 64 bytes / 4 bytes per float
    
    if (mode & GGML_ROPE_TYPE_NEOX) {
        // NeoX Mode: Work on complete heads to handle split pattern
        const int64_t total_work_units = batch * seq_len * heads;
        
        // Distribute work units across threads
        int64_t units_per_thread = total_work_units / num_threads;
        int64_t start_unit = thread_id * units_per_thread;
        int64_t end_unit = (thread_id == num_threads - 1) ? 
                           total_work_units : 
                           start_unit + units_per_thread;
        
        // Pre-calculate theta_scale
        const float theta_scale = fast_powf(freq_base, et_fdiv(-2.0f, (float)n_dims));
        
        for (int64_t unit = start_unit; unit < end_unit; unit++) {
            // Map work unit back to coordinates
            int64_t h = unit % heads;
            int64_t s = (unit / heads) % seq_len;
            int64_t b = unit / (heads * seq_len);
            
            const float* head_src = (const float*)((char*)src0_data + 
                b * src0->nb[3] + s * src0->nb[2] + h * src0->nb[1]);
            
            float* head_dst = (float*)((char*)dst_data +
                b * dst->nb[3] + s * dst->nb[2] + h * dst->nb[1]);
            
            const int32_t pos = src1_data[s] + rope_params->n_past;
            
            // Process cache lines within this head
            int64_t cachelines_in_head = (head_dim + elements_per_cacheline - 1) / elements_per_cacheline;
            
            for (int64_t cl = 0; cl < cachelines_in_head; cl++) {
                float* cacheline = head_dst + cl * elements_per_cacheline;
                
                // Copy source to destination first (for unmodified elements)
                for (int64_t elem = 0; elem < elements_per_cacheline && (cl * elements_per_cacheline + elem) < head_dim; elem++) {
                    cacheline[elem] = head_src[cl * elements_per_cacheline + elem];
                }
                
                // Process elements in this cache line
                for (int64_t elem = 0; elem < elements_per_cacheline && (cl * elements_per_cacheline + elem) < head_dim; elem++) {
                    int64_t dim_idx = cl * elements_per_cacheline + elem;
                    
                    if (dim_idx < n_dims / 2) {
                        // First half - pair with second half
                        float x0 = head_src[dim_idx];
                        float x1 = head_src[dim_idx + n_dims/2];
                        
                        // Calculate theta for this dimension pair
                        float theta = 1.0f;
                        for (int64_t j = 0; j < dim_idx; j++) {
                            theta *= theta_scale;
                        }
                        
                        const float ff = freq_factors ? freq_factors[dim_idx] : 1.0f;
                        const float angle = pos * et_fdiv(theta, ff) * freq_scale;
                        
                        const float cos_theta = et_cosf(angle);
                        const float sin_theta = et_sinf(angle);
                        
                        cacheline[elem] = x0 * cos_theta - x1 * sin_theta;
                        
                    } else if (dim_idx < n_dims) {
                        // Second half - pair with first half
                        int64_t pair_idx = dim_idx - n_dims/2;
                        float x0 = head_src[pair_idx];
                        float x1 = head_src[dim_idx];
                        
                        // Calculate theta for this dimension pair
                        float theta = 1.0f;
                        for (int64_t j = 0; j < pair_idx; j++) {
                            theta *= theta_scale;
                        }
                        
                        const float ff = freq_factors ? freq_factors[pair_idx] : 1.0f;
                        const float angle = pos * et_fdiv(theta, ff) * freq_scale;
                        
                        const float cos_theta = et_cosf(angle);
                        const float sin_theta = et_sinf(angle);
                        
                        cacheline[elem] = x0 * sin_theta + x1 * cos_theta;
                    }
                    // Elements beyond n_dims remain unchanged (already copied)
                }
            }
        }
    } else {
        // Standard Mode: Process cache lines directly across all data
        const int64_t total_elements = batch * seq_len * heads * head_dim;
        const int64_t total_cachelines = (total_elements + elements_per_cacheline - 1) / elements_per_cacheline;
        
        // Distribute cache lines across threads
        int64_t cachelines_per_thread = total_cachelines / num_threads;
        int64_t start_cacheline = thread_id * cachelines_per_thread;
        int64_t end_cacheline = (thread_id == num_threads - 1) ? 
                                total_cachelines : 
                                start_cacheline + cachelines_per_thread;
        
        // Pre-calculate theta_scale
        const float theta_scale = fast_powf(freq_base, et_fdiv(-2.0f, (float)n_dims));
        
        for (int64_t cl = start_cacheline; cl < end_cacheline; cl++) {
            float* cacheline_dst = dst_data + cl * elements_per_cacheline;
            const float* cacheline_src = src0_data + cl * elements_per_cacheline;
            
            // Copy source to destination first
            for (int64_t elem = 0; elem < elements_per_cacheline && (cl * elements_per_cacheline + elem) < total_elements; elem++) {
                cacheline_dst[elem] = cacheline_src[elem];
            }
            
            // Process pairs in this cache line
            const int64_t pairs_per_cacheline = elements_per_cacheline / 2;
            
            for (int64_t local_pair = 0; local_pair < pairs_per_cacheline; local_pair++) {
                int64_t global_element_idx = cl * elements_per_cacheline + local_pair * 2;
                
                if (global_element_idx + 1 >= total_elements) break;
                
                // Map back to [batch, seq, head, dim] coordinates
                int64_t dim_in_head = global_element_idx % head_dim;
                int64_t h = (global_element_idx / head_dim) % heads;
                int64_t s = (global_element_idx / (head_dim * heads)) % seq_len;
                int64_t b = global_element_idx / (head_dim * heads * seq_len);
                
                if (dim_in_head < n_dims && dim_in_head % 2 == 0) {
                    // Calculate position and theta
                    const int32_t pos = src1_data[s] + rope_params->n_past;
                    const int64_t pair_idx = dim_in_head / 2;
                    
                    float theta = 1.0f;
                    for (int64_t j = 0; j < pair_idx; j++) {
                        theta *= theta_scale;
                    }
                    
                    const float ff = freq_factors ? freq_factors[pair_idx] : 1.0f;
                    const float angle = pos * et_fdiv(theta, ff) * freq_scale;
                    
                    // Apply rotation to this pair
                    const float cos_theta = et_cosf(angle);
                    const float sin_theta = et_sinf(angle);
                    
                    float x0 = cacheline_dst[local_pair * 2];
                    float x1 = cacheline_dst[local_pair * 2 + 1];
                    
                    cacheline_dst[local_pair * 2]     = x0 * cos_theta - x1 * sin_theta;
                    cacheline_dst[local_pair * 2 + 1] = x0 * sin_theta + x1 * cos_theta;
                }
            }
        }
    }

    return 0;
}
