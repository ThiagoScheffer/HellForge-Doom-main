#include <cassert>
#include <cstdio>
#include <set>
#include <string>
static std::set<std::string> args;
static int M_CheckParm(char* p){return args.count(p)?1:0;}
int main(){
 const char* flags[]={"-nosmartoptimizations","-nosmartvisibility","-nosmartregions","-nosmartactors","-nosmartactorjobs","-nosmartactorprep","-nosmartliquidactors","-nosmartprops","-nosolidvolumeindex","-smartvisibility","-smartliquidactors","-smartprops","-solidvolumeindex"};
 for(unsigned m=0;m<(1u<<13);++m){
 args.clear(); for(unsigned j=0;j<13;++j)if(m&(1u<<j))args.insert(flags[j]);
 const bool smartOff=M_CheckParm((char*)"-nosmartoptimizations")!=0;
const bool smartEnabled=!smartOff&&M_CheckParm((char*)"-smartvisibility")!=0&&M_CheckParm((char*)"-nosmartvisibility")==0;
const bool regionEnabled=!smartOff&&M_CheckParm((char*)"-nosmartregions")==0;
const bool smartActors=!smartOff&&M_CheckParm((char*)"-nosmartactors")==0;
const bool smartActorJobs=!smartOff&&M_CheckParm((char*)"-nosmartactorjobs")==0;
const bool smartActorPrep=!smartOff&&M_CheckParm((char*)"-nosmartactorprep")==0;
const bool smartLiquidActors=!smartOff&&smartActors&&M_CheckParm((char*)"-nosmartliquidactors")==0;
const bool smartProps=!smartOff&&smartActors&&M_CheckParm((char*)"-nosmartprops")==0;
 const bool volumeIndexRequested=!M_CheckParm((char*)"-nosmartoptimizations")&&!M_CheckParm((char*)"-nosolidvolumeindex");
 auto has=[&](unsigned j){return (m&(1u<<j))!=0;};
 assert(smartOff==has(0));
 assert(smartEnabled==(!has(0)&&!has(1)&&has(9)));
 assert(regionEnabled==(!has(0)&&!has(2)));
 assert(smartActors==(!has(0)&&!has(3)));
 assert(smartActorJobs==(!has(0)&&!has(4)));
 assert(smartActorPrep==(!has(0)&&!has(5)));
 assert(smartLiquidActors==(!has(0)&&!has(3)&&!has(6)));
 assert(smartProps==(!has(0)&&!has(3)&&!has(7)));
 assert(volumeIndexRequested==(!has(0)&&!has(8)));
 }
 puts("PASS 8192 activation combinations, including conflicting legacy flags and master opt-out");
}
