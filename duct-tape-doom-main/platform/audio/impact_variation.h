#ifndef HF_IMPACT_VARIATION_H
#define HF_IMPACT_VARIATION_H
/* Bounded selection. With one take repetition is necessary; with two,
 * avoid the immediately previous take; with three or more avoid both.
 * The caller supplies cosmetic randomness, never gameplay RNG. */
static inline int HF_ImpactVariation(int count, int last, int previous, unsigned random)
{
    if (count <= 0) return -1;
    if (count == 1) return 0;
    int choices = count;
    if (last >= 0 && last < count) --choices;
    if (count > 2 && previous >= 0 && previous < count && previous != last) --choices;
    unsigned pick = random % (unsigned)choices;
    for (int i = 0; i < count; ++i) {
        if (i == last || (count > 2 && i == previous)) continue;
        if (!pick) return i;
        --pick;
    }
    return 0; /* unreachable for a valid count */
}
#endif
