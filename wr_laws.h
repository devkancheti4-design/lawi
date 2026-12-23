/* wr_laws.h -- machine-authored, proven lanes of the reasoner query core */
#include <stdint.h>
static inline int32_t L_NEG(int32_t x) { return ((x - x) - (x >> 31)); }
static inline int32_t L_LE(int32_t x) { return ((x - x) - ((x - 1) >> 31)); }
static inline int32_t L_EQ0(int32_t x) { return ((x >> 31) - ((x - 1) >> 31)); }
static inline int32_t L_SLOT(int32_t x) { return (2097151 & (((int)((unsigned)(x) * (unsigned)(-1640531535))) >> (11 & 31))); }
static inline int32_t L_PROBE(int32_t x) { return (2097151 & (x - 2097151)); }
