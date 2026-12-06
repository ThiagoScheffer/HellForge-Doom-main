/* Compile the production hook header as C, as used by the Doom core. */
#include "performance_engine.h"
extern void test_advance(unsigned ms);
void test_c_tic(void) {
    HF_PERF_CALL(Tic, test_advance(2);
        HF_PERF_CALL(World,test_advance(3));
        HFPerf_Count(HFCount_ThinkerVisits));
}
