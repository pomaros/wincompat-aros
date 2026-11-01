/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
/* W-CPU workload, included by console.c when PROBE_CPU is defined.
 * Every check compares against a known constant or an independent scalar
 * computation and exits with a distinct code on mismatch:
 *  - atomics: four threads contend on fetch-add, a compare-exchange
 *    spinlock guarding plain data, a 64-bit add and a 16-byte CAS pair;
 *  - jit: generated code is written, protected executable, flushed, run,
 *    rewritten and run again (W^X: never writable and executable at once);
 *  - callback: ntdll qsort calls back into this module's comparator;
 *  - simd (x64): every extension CPUID/XCR0 advertises among SSE2, SSSE3,
 *    SSE4.1, SSE4.2, POPCNT, AVX, AVX2, FMA, BMI1, BMI2, AES and PCLMUL
 *    executes with known results; two threads also loop SSE2 arithmetic
 *    against a scalar reference to check per-thread vector state;
 *  - simd (ARM64): NEON arithmetic against a scalar reference. */

__declspec(dllimport) void __cdecl qsort(void *, SIZE_T, SIZE_T, int (__cdecl *)(const void *, const void *));

#define CPU_THREADS 4
#define CPU_ITERATIONS 20000
static volatile LONG cpu_counter, cpu_lock;
static volatile LONGLONG cpu_sum64;
static LONG cpu_plain;
static unsigned __int128 cpu_pair __attribute__((aligned(16)));
static volatile LONG cpu_go;

static DWORD WINAPI cpu_atomic_worker(void *argument)
{
    LONGLONG step = (LONGLONG)(ULONG_PTR)argument + 1;
    while (!__atomic_load_n(&cpu_go, __ATOMIC_ACQUIRE)) {}
    for (int i = 0; i < CPU_ITERATIONS; ++i) {
        __atomic_fetch_add(&cpu_counter, 1, __ATOMIC_SEQ_CST);
        __atomic_fetch_add(&cpu_sum64, step, __ATOMIC_SEQ_CST);
        LONG expected = 0;
        while (!__atomic_compare_exchange_n(&cpu_lock, &expected, 1, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
            expected = 0;
        LONG value = cpu_plain;
        cpu_plain = value + 1;
        __atomic_store_n(&cpu_lock, 0, __ATOMIC_RELEASE);
        unsigned __int128 old = cpu_pair, next;
        do {
            next = old + (((unsigned __int128)1 << 64) | 1);
        } while (!__sync_bool_compare_and_swap(&cpu_pair, old, next) && ((old = cpu_pair), 1));
    }
    return 0;
}

static void cpu_atomics(void)
{
    HANDLE threads[CPU_THREADS];
    for (ULONG_PTR i = 0; i < CPU_THREADS; ++i) {
        threads[i] = CreateThread(NULL, 0, cpu_atomic_worker, (void *)i, 0, NULL);
        if (!threads[i]) fail(60);
    }
    __atomic_store_n(&cpu_go, 1, __ATOMIC_RELEASE);
    if (WaitForMultipleObjects(CPU_THREADS, threads, TRUE, 120000) != WAIT_OBJECT_0) fail(61);
    for (int i = 0; i < CPU_THREADS; ++i) {
        DWORD code;
        if (!GetExitCodeThread(threads[i], &code) || code) fail(62);
        if (!CloseHandle(threads[i])) fail(63);
    }
    const LONG total = CPU_THREADS * CPU_ITERATIONS;
    if (cpu_counter != total) fail(64);
    if (cpu_plain != total) fail(65);
    if (cpu_sum64 != (LONGLONG)CPU_ITERATIONS * (1 + 2 + 3 + 4)) fail(66);
    if ((ULONGLONG)cpu_pair != (ULONGLONG)total || (ULONGLONG)(cpu_pair >> 64) != (ULONGLONG)total) fail(67);
}

typedef int (*cpu_generated)(void);
static void cpu_emit(unsigned char *code, int value)
{
#if defined(__aarch64__)
    DWORD words[2] = {0x52800000u | ((DWORD)value << 5), 0xd65f03c0u}; /* movz w0,#value; ret */
    for (int i = 0; i < 8; ++i) code[i] = ((unsigned char *)words)[i];
#else
    code[0] = 0xb8; /* mov eax, imm32; ret */
    code[1] = (unsigned char)value; code[2] = (unsigned char)(value >> 8);
    code[3] = (unsigned char)(value >> 16); code[4] = (unsigned char)(value >> 24);
    code[5] = 0xc3;
#endif
}
static int cpu_run_generated(unsigned char *code, int value)
{
    DWORD old;
    if (!VirtualProtect(code, 4096, PAGE_READWRITE, &old)) fail(70);
    cpu_emit(code, value);
    if (!VirtualProtect(code, 4096, PAGE_EXECUTE_READ, &old) || old != PAGE_READWRITE) fail(71);
    if (!FlushInstructionCache((HANDLE)~(ULONG_PTR)0, code, 4096)) fail(72);
    return ((cpu_generated)(void *)code)();
}
static void cpu_jit(void)
{
    unsigned char *code = VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!code) fail(73);
    if (cpu_run_generated(code, 41) != 41) fail(74);
    if (cpu_run_generated(code, 0x1234) != 0x1234) fail(75);
    if (!VirtualFree(code, 0, MEM_RELEASE)) fail(76);
}

static volatile LONG cpu_compares;
static int __cdecl cpu_compare(const void *a, const void *b)
{
    __atomic_fetch_add(&cpu_compares, 1, __ATOMIC_RELAXED);
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}
static void cpu_callback(void)
{
    int values[64];
    unsigned seed = 12345;
    LONGLONG before = 0, after = 0;
    for (int i = 0; i < 64; ++i) {
        seed = seed * 1103515245u + 12345u;
        values[i] = (int)(seed >> 8) - (1 << 22);
        before += values[i];
    }
    qsort(values, 64, sizeof(values[0]), cpu_compare);
    for (int i = 0; i < 64; ++i) {
        after += values[i];
        if (i && values[i - 1] > values[i]) fail(80);
    }
    if (before != after) fail(81);
    if (cpu_compares < 63) fail(82);
}

#if defined(__x86_64__)
#include <cpuid.h>
#include <immintrin.h>
#define SIMD_SSE2 0x1
#define SIMD_SSSE3 0x2
#define SIMD_SSE41 0x4
#define SIMD_SSE42 0x8
#define SIMD_POPCNT 0x10
#define SIMD_AVX 0x20
#define SIMD_AVX2 0x40
#define SIMD_FMA 0x80
#define SIMD_BMI1 0x100
#define SIMD_BMI2 0x200
#define SIMD_AES 0x400
#define SIMD_PCLMUL 0x800
#define SIMD_LZCNT 0x1000
static void check32(const void *vector, const int *expected, int count, UINT code)
{
    const int *lanes = vector;
    for (int i = 0; i < count; ++i) if (lanes[i] != expected[i]) fail(code);
}
__attribute__((target("sse2"))) static void simd_sse2(void)
{
    __m128i sum = _mm_add_epi32(_mm_setr_epi32(1, 2, 3, 4), _mm_setr_epi32(10, 20, 30, 40));
    static const int e1[] = {11, 22, 33, 44}; check32(&sum, e1, 4, 100);
    __m128i bytes = _mm_setr_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15);
    __m128i sad = _mm_sad_epu8(bytes, _mm_setzero_si128());
    static const int e2[] = {28, 0, 92, 0}; check32(&sad, e2, 4, 101);
    __m128d root = _mm_sqrt_pd(_mm_setr_pd(4.0, 9.0));
    __m128i truncated = _mm_cvttpd_epi32(_mm_add_pd(root, _mm_set1_pd(0.75)));
    static const int e3[] = {2, 3, 0, 0}; check32(&truncated, e3, 4, 102);
    __m128i packed = _mm_packs_epi32(_mm_setr_epi32(70000, -70000, 5, -5), _mm_setzero_si128());
    short *halves = (short *)&packed;
    if (halves[0] != 32767 || halves[1] != -32768 || halves[2] != 5 || halves[3] != -5) fail(103);
}
__attribute__((target("ssse3"))) static void simd_ssse3(void)
{
    __m128i bytes = _mm_setr_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15);
    __m128i reversed = _mm_shuffle_epi8(bytes, _mm_setr_epi8(15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0));
    unsigned char *b = (unsigned char *)&reversed;
    for (int i = 0; i < 16; ++i) if (b[i] != 15 - i) fail(110);
    __m128i absolute = _mm_abs_epi32(_mm_setr_epi32(-5, 7, -2147483647, 0));
    static const int e1[] = {5, 7, 2147483647, 0}; check32(&absolute, e1, 4, 111);
}
__attribute__((target("sse4.1"))) static void simd_sse41(void)
{
    __m128i product = _mm_mullo_epi32(_mm_setr_epi32(1, 2, 3, 4), _mm_setr_epi32(-1, 100000, 7, 0x10000));
    static const int e1[] = {-1, 200000, 21, 0x40000}; check32(&product, e1, 4, 120);
    __m128d floors = _mm_floor_pd(_mm_setr_pd(-1.5, 2.5));
    double *f = (double *)&floors; if (f[0] != -2.0 || f[1] != 2.0) fail(121);
    __m128 dot = _mm_dp_ps(_mm_setr_ps(1, 2, 3, 4), _mm_setr_ps(5, 6, 7, 8), 0xf1);
    if (_mm_cvtss_f32(dot) != 70.0f) fail(122);
    __m128i blended = _mm_blendv_epi8(_mm_set1_epi8(1), _mm_set1_epi8(2), _mm_setr_epi32(-1, 0, -1, 0));
    static const int e2[] = {0x02020202, 0x01010101, 0x02020202, 0x01010101}; check32(&blended, e2, 4, 123);
    if (_mm_extract_epi32(_mm_max_epu32(_mm_set1_epi32(-1), _mm_set1_epi32(3)), 2) != -1) fail(124);
}
static unsigned crc32c_scalar(unsigned crc, unsigned value)
{
    for (int i = 0; i < 4; ++i) {
        crc ^= (value >> (8 * i)) & 0xff;
        for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0x82f63b78u & (0u - (crc & 1)));
    }
    return crc;
}
__attribute__((target("sse4.2"))) static void simd_sse42(void)
{
    unsigned crc = 0xffffffffu, scalar = 0xffffffffu;
    for (unsigned v = 0; v < 64; ++v) {
        crc = _mm_crc32_u32(crc, v * 0x9e3779b9u);
        scalar = crc32c_scalar(scalar, v * 0x9e3779b9u);
    }
    if (crc != scalar) fail(130);
    if ((~_mm_crc32_u8(0xffffffffu, 'a') & 0xffffffffu) != 0xc1d04330u) fail(131);
    static const char hay[16] = "hello world", needle[16] = "lo";
    int index = _mm_cmpistri(_mm_loadu_si128((const __m128i *)needle), _mm_loadu_si128((const __m128i *)hay),
        _SIDD_UBYTE_OPS | _SIDD_CMP_EQUAL_ORDERED);
    if (index != 3) fail(132);
}
__attribute__((target("popcnt"))) static void simd_popcnt(void)
{
    volatile unsigned long long value = 0xf0f0f0f0f0f0f0f1ull, high = 0xffff000000000000ull;
    if (__builtin_popcountll(value) != 33) fail(140);
    if (__builtin_popcountll(high) != 16) fail(141);
}
__attribute__((target("lzcnt"))) static void simd_lzcnt(void)
{
    unsigned long long value = 0x0000100000000000ull, zero = 0, a, b;
    __asm__ volatile("lzcntq %1, %0" : "=r"(a) : "r"(value));
    __asm__ volatile("lzcntq %1, %0" : "=r"(b) : "r"(zero));
    if (a != 19 || b != 64) fail(220);
}
/* Base ISA 64-bit rotates by counts above 31 and below 32. */
static void cpu_rotates(void)
{
    unsigned long long left = 0x0123456789abcdefull, right = 0x0123456789abcdefull;
    unsigned char count = 40;
    __asm__ volatile("rolq %%cl, %0" : "+r"(left) : "c"(count));
    __asm__ volatile("rorq %%cl, %0" : "+r"(right) : "c"(count));
    if (left != 0xabcdef0123456789ull || right != 0x6789abcdef012345ull) fail(225);
    left = 0x8000000000000001ull;
    __asm__ volatile("rolq $4, %0" : "+r"(left));
    if (left != 0x0000000000000018ull) fail(226);
}
__attribute__((target("avx"))) static void simd_avx(void)
{
    __m256d sum = _mm256_add_pd(_mm256_setr_pd(1, 2, 3, 4), _mm256_set1_pd(0.5));
    __m256d swapped = _mm256_permute2f128_pd(sum, sum, 0x01);
    double *d = (double *)&swapped;
    if (d[0] != 3.5 || d[1] != 4.5 || d[2] != 1.5 || d[3] != 2.5) fail(150);
    __m256 product = _mm256_mul_ps(_mm256_set1_ps(1.5f), _mm256_setr_ps(1, 2, 3, 4, 5, 6, 7, 8));
    float *p = (float *)&product;
    for (int i = 0; i < 8; ++i) if (p[i] != 1.5f * (i + 1)) fail(151);
}
__attribute__((target("avx2"))) static void simd_avx2(void)
{
    __m256i permuted = _mm256_permutevar8x32_epi32(_mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7),
        _mm256_setr_epi32(7, 6, 5, 4, 3, 2, 1, 0));
    static const int e1[] = {7, 6, 5, 4, 3, 2, 1, 0}; check32(&permuted, e1, 8, 160);
    __m256i shifted = _mm256_srlv_epi32(_mm256_set1_epi32(256), _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 40));
    static const int e2[] = {256, 128, 64, 32, 16, 8, 4, 0}; check32(&shifted, e2, 8, 161);
    __m256i sum = _mm256_add_epi32(_mm256_set1_epi32(0x7fffffff), _mm256_set1_epi32(1));
    static const int e3[] = {(int)0x80000000, (int)0x80000000, (int)0x80000000, (int)0x80000000,
        (int)0x80000000, (int)0x80000000, (int)0x80000000, (int)0x80000000};
    check32(&sum, e3, 8, 162);
}
__attribute__((target("fma,avx"))) static void simd_fma(void)
{
    __m256d fused = _mm256_fmadd_pd(_mm256_set1_pd(2.0), _mm256_set1_pd(3.0), _mm256_set1_pd(1.0));
    double *d = (double *)&fused;
    for (int i = 0; i < 4; ++i) if (d[i] != 7.0) fail(170);
    /* A single rounding: (1+2^-30)^2 - (1+2^-29) is exactly 2^-60. */
    __m128d x = _mm_set_sd(1.0 + 0x1p-30);
    __m128d r = _mm_fmsub_sd(x, x, _mm_set_sd(1.0 + 0x1p-29));
    if (_mm_cvtsd_f64(r) != 0x1p-60) fail(171);
}
__attribute__((target("bmi"))) static void simd_bmi1(void)
{
    volatile unsigned long long a = 0x80, b = 0xf0, c = 0xff, d = 0xc;
    if (_tzcnt_u64(a) != 7 || _andn_u64(b, c) != 0x0f || _blsr_u64(d) != 0x8) fail(180);
}
__attribute__((target("bmi2"))) static void simd_bmi2(void)
{
    volatile unsigned long long src = 0x5, mask = 0xf0, wide = 0xff;
    if (_pdep_u64(src, mask) != 0x50 || _pext_u64(0x50, mask) != 0x5 || _bzhi_u64(wide, 4) != 0xf) fail(190);
    unsigned long long high, low = _mulx_u64(0xffffffffffffffffull, 3, &high);
    if (low != 0xfffffffffffffffdull || high != 2) fail(191);
    unsigned long long one = 1, by40, by4;
    __asm__ volatile("rorxq $40, %1, %0" : "=r"(by40) : "r"(one));
    __asm__ volatile("rorxq $4, %1, %0" : "=r"(by4) : "r"(one));
    if (by40 != 0x1000000ull || by4 != 0x1000000000000000ull) fail(192);
}
__attribute__((target("aes"))) static void simd_aes(void)
{
    __m128i round = _mm_aesenc_si128(_mm_setzero_si128(), _mm_setzero_si128());
    unsigned char *b = (unsigned char *)&round;
    for (int i = 0; i < 16; ++i) if (b[i] != 0x63) fail(200);
}
__attribute__((target("pclmul,sse4.1"))) static void simd_pclmul(void)
{
    __m128i product = _mm_clmulepi64_si128(_mm_set_epi64x(0, 3), _mm_set_epi64x(0, 3), 0x00);
    if (_mm_cvtsi128_si64(product) != 5) fail(210);
    product = _mm_clmulepi64_si128(_mm_set_epi64x(0, (long long)0x8000000000000000ull), _mm_set_epi64x(0, 2), 0x00);
    if (_mm_cvtsi128_si64(product) != 0 || _mm_extract_epi64(product, 1) != 1) fail(211);
}
__attribute__((target("xsave"))) static unsigned long long cpu_xcr0(void) { return _xgetbv(0); }
static unsigned cpu_simd_advertised(void)
{
    unsigned a, b, c, d, mask = 0;
    if (!__get_cpuid(1, &a, &b, &c, &d)) fail(90);
    if (d & bit_SSE2) mask |= SIMD_SSE2;
    if (c & bit_SSSE3) mask |= SIMD_SSSE3;
    if (c & bit_SSE4_1) mask |= SIMD_SSE41;
    if (c & bit_SSE4_2) mask |= SIMD_SSE42;
    if (c & bit_POPCNT) mask |= SIMD_POPCNT;
    if (c & bit_AES) mask |= SIMD_AES;
    if (c & bit_PCLMUL) mask |= SIMD_PCLMUL;
    int ymm = (c & bit_OSXSAVE) && (cpu_xcr0() & 6) == 6;
    if (ymm && (c & bit_AVX)) mask |= SIMD_AVX;
    if (ymm && (c & bit_FMA)) mask |= SIMD_FMA;
    if (__get_cpuid(0x80000001, &a, &b, &c, &d) && (c & bit_LZCNT)) mask |= SIMD_LZCNT;
    if (__get_cpuid_count(7, 0, &a, &b, &c, &d)) {
        if (ymm && (b & bit_AVX2)) mask |= SIMD_AVX2;
        if (b & bit_BMI) mask |= SIMD_BMI1;
        if (b & bit_BMI2) mask |= SIMD_BMI2;
    }
    if ((mask & SIMD_SSE2) != !!IsProcessorFeaturePresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE) * SIMD_SSE2) fail(91);
    if ((mask & SIMD_SSE41) != !!IsProcessorFeaturePresent(PF_SSE4_1_INSTRUCTIONS_AVAILABLE) * SIMD_SSE41) fail(92);
    if ((mask & SIMD_AVX) != !!IsProcessorFeaturePresent(PF_AVX_INSTRUCTIONS_AVAILABLE) * SIMD_AVX) fail(93);
    return mask;
}
static unsigned cpu_simd(void)
{
    unsigned mask = cpu_simd_advertised();
    if (mask & SIMD_SSE2) simd_sse2();
    if (mask & SIMD_SSSE3) simd_ssse3();
    if (mask & SIMD_SSE41) simd_sse41();
    if (mask & SIMD_SSE42) simd_sse42();
    if (mask & SIMD_POPCNT) simd_popcnt();
    if (mask & SIMD_AVX) simd_avx();
    if (mask & SIMD_AVX2) simd_avx2();
    if (mask & SIMD_FMA) simd_fma();
    if (mask & SIMD_BMI1) simd_bmi1();
    if (mask & SIMD_BMI2) simd_bmi2();
    if (mask & SIMD_AES) simd_aes();
    if ((mask & SIMD_PCLMUL) && (mask & SIMD_SSE41)) simd_pclmul();
    if (mask & SIMD_LZCNT) simd_lzcnt();
    cpu_rotates();
    return mask;
}
/* Per-thread vector state: each thread keeps a running SSE2 sum and checks
 * it against scalar arithmetic on every iteration across preemption. */
__attribute__((target("sse2"))) static DWORD WINAPI cpu_vector_worker(void *argument)
{
    int seed = (int)(ULONG_PTR)argument * 1000 + 1;
    __m128i acc = _mm_setzero_si128();
    int scalar[4] = {0, 0, 0, 0};
    for (int i = 0; i < 3000; ++i) {
        __m128i step = _mm_setr_epi32(seed + i, seed - i, seed * 3 + i, i);
        acc = _mm_add_epi32(acc, step);
        scalar[0] += seed + i; scalar[1] += seed - i; scalar[2] += seed * 3 + i; scalar[3] += i;
        int lanes[4]; _mm_storeu_si128((__m128i *)lanes, acc);
        for (int k = 0; k < 4; ++k) if (lanes[k] != scalar[k]) return 1;
    }
    return 0;
}
#else
#include <arm_neon.h>
static DWORD WINAPI cpu_vector_worker(void *argument)
{
    int seed = (int)(ULONG_PTR)argument * 1000 + 1;
    int32x4_t acc = vdupq_n_s32(0);
    int scalar[4] = {0, 0, 0, 0};
    for (int i = 0; i < 3000; ++i) {
        int lanes_in[4] = {seed + i, seed - i, seed * 3 + i, i};
        acc = vaddq_s32(acc, vld1q_s32(lanes_in));
        for (int k = 0; k < 4; ++k) scalar[k] += lanes_in[k];
        int lanes[4]; vst1q_s32(lanes, acc);
        for (int k = 0; k < 4; ++k) if (lanes[k] != scalar[k]) return 1;
    }
    return 0;
}
static unsigned cpu_simd(void)
{
    /* NEON is architectural on ARM64 Windows; the feature must be advertised. */
    if (!IsProcessorFeaturePresent(PF_ARM_NEON_INSTRUCTIONS_AVAILABLE)) fail(95);
    return 0;
}
#endif
/* Message passing: once the reader sees flag i, data must be at least i.
 * x64 checks the TSO contract with plain volatile stores and loads; ARM64
 * checks its acquire/release contract. */
#define MP_ROUNDS 100000
static volatile LONG mp_data, mp_flag;
static volatile LONG mp_violations;
static DWORD WINAPI mp_writer(void *unused)
{
    (void)unused;
    for (LONG i = 1; i <= MP_ROUNDS; ++i) {
#if defined(__x86_64__)
        mp_data = i;
        mp_flag = i;
#else
        __atomic_store_n(&mp_data, i, __ATOMIC_RELAXED);
        __atomic_store_n(&mp_flag, i, __ATOMIC_RELEASE);
#endif
    }
    return 0;
}
static DWORD WINAPI mp_reader(void *unused)
{
    (void)unused;
    LONG flag, data, violations = 0;
    do {
#if defined(__x86_64__)
        flag = mp_flag;
        data = mp_data;
#else
        flag = __atomic_load_n(&mp_flag, __ATOMIC_ACQUIRE);
        data = __atomic_load_n(&mp_data, __ATOMIC_RELAXED);
#endif
        if (data < flag) ++violations;
    } while (flag < MP_ROUNDS);
    mp_violations = violations;
    return 0;
}
static void cpu_ordering(void)
{
    HANDLE threads[2];
    threads[0] = CreateThread(NULL, 0, mp_reader, NULL, 0, NULL);
    threads[1] = CreateThread(NULL, 0, mp_writer, NULL, 0, NULL);
    if (!threads[0] || !threads[1]) fail(240);
    if (WaitForMultipleObjects(2, threads, TRUE, 300000) != WAIT_OBJECT_0) fail(241);
    for (int i = 0; i < 2; ++i) {
        DWORD code;
        if (!GetExitCodeThread(threads[i], &code) || code) fail(242);
        if (!CloseHandle(threads[i])) fail(243);
    }
    if (mp_violations) fail(244);
}
#if defined(__x86_64__)
/* x87 at double-representable results under the default control word:
 * arithmetic, rounding control, integer store, partial remainder,
 * logarithm, constants and compares. */
static void cpu_x87(void)
{
    double quotient, root, down, nearest, pi, remainder, logarithm;
    int stored;
    unsigned short saved, control;
    __asm__ volatile("fildl %2\n\tfildl %3\n\tfdivrp\n\tfstpl %0\n\tfildl %4\n\tfsqrt\n\tfstpl %1"
        : "=m"(quotient), "=m"(root) : "m"((int){7}), "m"((int){3}), "m"((int){16}));
    volatile double seven = 7.0, three = 3.0;
    if (quotient != seven / three) fail(230);
    if (root != 4.0) fail(236);
    __asm__ volatile("fnstcw %0" : "=m"(saved));
    if (saved != 0x27f) fail(237);
    control = (unsigned short)((saved & ~0x0c00) | 0x0400); /* round down */
    __asm__ volatile("fldcw %1\n\tfldl %2\n\tfrndint\n\tfstpl %0" : "=m"(down) : "m"(control), "m"((double){-1.5}));
    control = (unsigned short)(saved & ~0x0c00); /* nearest even */
    __asm__ volatile("fldcw %2\n\tfldl %3\n\tfrndint\n\tfstpl %0\n\tfldl %4\n\tfistpl %1"
        : "=m"(nearest), "=m"(stored) : "m"(control), "m"((double){2.5}), "m"((double){3.5}));
    __asm__ volatile("fldcw %0" : : "m"(saved));
    if (down != -2.0 || nearest != 2.0 || stored != 4) fail(231);
    __asm__ volatile("fldpi\n\tfstpl %0" : "=m"(pi));
    if (pi != 3.141592653589793) fail(232);
    __asm__ volatile("fldl %2\n\tfldl %1\n\t1:\n\tfprem\n\tfnstsw %%ax\n\ttestw $0x400, %%ax\n\tjnz 1b\n\tfstp %%st(1)\n\tfstpl %0"
        : "=m"(remainder) : "m"((double){10.0}), "m"((double){3.0}) : "ax");
    if (remainder != 1.0) fail(233);
    __asm__ volatile("fld1\n\tfldl %1\n\tfyl2x\n\tfstpl %0" : "=m"(logarithm) : "m"((double){8.0}));
    if (logarithm != 3.0) fail(234);
    unsigned char below;
    __asm__ volatile("fldl %2\n\tfldl %1\n\tfcomip %%st(1), %%st\n\tfstp %%st(0)\n\tsetb %0"
        : "=r"(below) : "m"((double){1.0}), "m"((double){2.0}));
    if (!below) fail(235);
}
#endif
static void cpu_vectors(void)
{
    HANDLE threads[2];
    for (ULONG_PTR i = 0; i < 2; ++i) {
        threads[i] = CreateThread(NULL, 0, cpu_vector_worker, (void *)(i + 1), 0, NULL);
        if (!threads[i]) fail(84);
    }
    if (WaitForMultipleObjects(2, threads, TRUE, 120000) != WAIT_OBJECT_0) fail(85);
    for (int i = 0; i < 2; ++i) {
        DWORD code;
        if (!GetExitCodeThread(threads[i], &code) || code) fail(86);
        if (!CloseHandle(threads[i])) fail(87);
    }
}
static unsigned cpu_workload(void)
{
    cpu_atomics();
    cpu_jit();
    cpu_callback();
    unsigned mask = cpu_simd();
    cpu_vectors();
    cpu_ordering();
#if defined(__x86_64__)
    cpu_x87();
#endif
    return mask;
}
