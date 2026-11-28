// Preserve the previous concrete assembly while ordinary map batches rebuild.
struct SolidAssembly {
 struct Range {size_t first,count;unsigned revision;};
 std::vector<Vertex> vertices;
 std::map<uint64_t,Range> ranges;
 int material=0;bool active=false;
};
static SolidAssembly solidAssembly;
static void retainSolidAssembly(){
 if(!solidAssembly.active)return;
 auto it=batches.find(solidAssembly.material);
 if(it!=batches.end())it->second.swap(solidAssembly.vertices);
 solidAssembly.active=false;
}
// Replace only edited world tiles. Original map faces outside these boxes
// retain their texture coordinates, lighting and material.
static bool solidMeshDefaultOn(const char* disableFlag){
 return !M_CheckParm((char*)"-nosmartoptimizations")&&!M_CheckParm((char*)disableFlag);
}
static void buildSolidMapMesh(){
 const auto* world=SV_MapWorld();if(!world||!world->cutCount())return;
 static const bool profileMesh=M_CheckParm((char*)"-profileskins")!=0;
 static const bool fastPartition=solidMeshDefaultOn("-nosolidpartitionfast");
 static const bool fastVertices=solidMeshDefaultOn("-nosolidvertexreuse");
 static const bool parallelTiles=solidMeshDefaultOn("-nosolidtilethreads");
 static const bool verifyTiles=M_CheckParm((char*)"-verifysolidtilethreads")!=0;
 auto meshStart=profileMesh?SDL_GetPerformanceCounter():0;
 static int lastReportTic=-1,lastReportLevel=-1;
 struct SkinCounts {size_t wholeHits=0,skinHits=0,skinMisses=0,patchHits=0,patchMisses=0,partitions=0,polygons=0;};
 struct Face {int material;Vertex a,b,c;lab::Vec normal;};
 struct Cached {uint64_t id=0;unsigned revision=~0u;std::map<int,std::vector<Vertex>> vertices;};
 struct SkinCache {uint64_t revision=0;std::vector<Vertex> source,output;};
 static uint64_t nextSection=0;
 static int colorMode=-1;
 static unsigned level=~0u;static std::map<lab::TileKey,Cached> cached;
 struct BatchCache {SkinCache whole;std::vector<Vertex> work;std::map<uint64_t,SkinCache> skins,patches;};
 static std::map<int,BatchCache> batchCaches;
 struct DamageBounds {unsigned revision=~0u;lab::Vec lo,hi;};
 static std::map<lab::TileKey,DamageBounds> damageBounds;
 if(level!=r_levelserial||colorMode!=settings.materialRubble){colorMode=settings.materialRubble;level=r_levelserial;cached.clear();batchCaches.clear();damageBounds.clear();solidAssembly.vertices.clear();solidAssembly.ranges.clear();}
 auto pos=[](const Vertex& v){return lab::Vec{v.x,v.y,v.z};};
 auto interpolate=[](Vertex a,const Vertex& b,float t){
  auto lerp=[&](float x,float y){return x+(y-x)*t;};
  a.x=lerp(a.x,b.x);a.y=lerp(a.y,b.y);a.z=lerp(a.z,b.z);
  a.u=lerp(a.u,b.u);a.v=lerp(a.v,b.v);a.light=lerp(a.light,b.light);
  a.red=lerp(a.red,b.red);a.green=lerp(a.green,b.green);a.blue=lerp(a.blue,b.blue);
  a.sunU=lerp(a.sunU,b.sunU);a.sunV=lerp(a.sunV,b.sunV);return a;
 };
 auto overlap=[](const Face& f,lab::Vec lo,lab::Vec hi){
  return std::max({f.a.x,f.b.x,f.c.x})>=lo.x&&std::min({f.a.x,f.b.x,f.c.x})<=hi.x&&
   std::max({f.a.y,f.b.y,f.c.y})>=lo.y&&std::min({f.a.y,f.b.y,f.c.y})<=hi.y&&
   std::max({f.a.z,f.b.z,f.c.z})>=lo.z&&std::min({f.a.z,f.b.z,f.c.z})<=hi.z;
 };
 int rock=W_CheckNumForName((char*)"DIGROCK");
 int concrete=rock>=0?-1-rock:R_TextureNumForName((char*)"GRAY1");
 if(rock>=0)lumpImage(rock,true);else wallImage(concrete);
 // Keep the original faces and cut only the opening, rather than replacing
 // an entire tile with an approximation of its textures and light bakes.
 std::vector<std::pair<lab::Vec,lab::Vec>> boxes;
 std::vector<unsigned> boxRevisions;
 uint64_t revision=1469598103934665603ULL;
 for(const auto& entry:world->tiles())if(entry.second.edited){
  auto& bounds=damageBounds[entry.first];const auto& volume=entry.second.volume;
  if(bounds.revision!=entry.second.revision){
   bounds.revision=entry.second.revision;
   bounds.lo=volume.point(16,16,16);bounds.hi=volume.origin;
   for(int z=0;z<volume.nz;++z)for(int y=0;y<volume.ny;++y)for(int x=0;x<volume.nx;++x){
    auto i=volume.index(x,y,z);if(volume.density[i]>=volume.base[i]-.01f)continue;
    auto p=volume.point(x,y,z);
    bounds.lo={std::min(bounds.lo.x,p.x-4),std::min(bounds.lo.y,p.y-4),std::min(bounds.lo.z,p.z-4)};
    bounds.hi={std::max(bounds.hi.x,p.x+4),std::max(bounds.hi.y,p.y+4),std::max(bounds.hi.z,p.z+4)};
   }
  }
  boxes.push_back({bounds.lo,bounds.hi});
  boxRevisions.push_back(entry.second.revision);
  revision=(revision^entry.second.revision)*1099511628211ULL;
 }
 auto boxesEnd=profileMesh?SDL_GetPerformanceCounter():0;
 // Give each material exclusive cache ownership before dispatch. Geometry and
 // sampled world fields are read-only until all workers have joined.
 struct SkinJob {std::pair<const int,std::vector<Vertex>>* batch;BatchCache* cache;};
 std::vector<SkinJob> jobs;
 for(auto& batch:batches)jobs.push_back({&batch,&batchCaches[batch.first]});
 std::vector<SkinCounts> counts(profileMesh?jobs.size():0);
 auto clipBatch=[&](int index){
  SkinCounts* stats=profileMesh?&counts[index]:nullptr;
  auto& batch=*jobs[index].batch;auto& cache=*jobs[index].cache;
  auto& skins=cache.skins;auto& patches=cache.patches;
  if(skins.size()>30000)skins.clear();
  if(patches.size()>100000)patches.clear();
  auto& whole=cache.whole;
  if(whole.revision==revision&&whole.source.size()==batch.second.size()&&
     (batch.second.empty()||!memcmp(whole.source.data(),batch.second.data(),batch.second.size()*sizeof(Vertex)))){
   if(stats)++stats->wholeHits;
   batch.second=whole.output;return;
  }
  whole.source=batch.second;whole.revision=revision;
  auto& output=cache.work;output.clear();output.reserve(batch.second.size());
  auto carve=[&](auto&& self,Vertex a,Vertex b,Vertex c,int depth,const std::vector<size_t>& candidates)->void{
   Face face{batch.first,a,b,c,{}};std::vector<size_t> nearby;
   for(size_t i:candidates)if(overlap(face,boxes[i].first,boxes[i].second))nearby.push_back(i);
   if(nearby.empty()){output.insert(output.end(),{a,b,c});return;}
   float ab=lab::length(pos(a)-pos(b)),bc=lab::length(pos(b)-pos(c)),ca=lab::length(pos(c)-pos(a));
   float edge=std::max({ab,bc,ca});
   if(edge>16&&depth<32){
    // Long, thin door strips must not subdivide in both directions until
    // their short edge is thousands of times smaller than a field cell.
    if(ab>=bc&&ab>=ca){Vertex middle=interpolate(a,b,.5f);self(self,a,middle,c,depth+1,nearby);self(self,middle,b,c,depth+1,nearby);}
    else if(bc>=ca){Vertex middle=interpolate(b,c,.5f);self(self,a,b,middle,depth+1,nearby);self(self,a,middle,c,depth+1,nearby);}
    else {Vertex middle=interpolate(c,a,.5f);self(self,a,b,middle,depth+1,nearby);self(self,middle,b,c,depth+1,nearby);}
    return;
   }
   Vertex source[3]={a,b,c};uint64_t patchHash=uint64_t(batch.first);
   const auto* patchBytes=reinterpret_cast<const unsigned char*>(source);
   for(size_t i=0;i<sizeof(source);++i)patchHash=(patchHash^patchBytes[i])*1099511628211ULL;
   bool mayRemove=true;
   uint64_t stamp=world->skinStamp({std::min({a.x,b.x,c.x}),std::min({a.y,b.y,c.y}),std::min({a.z,b.z,c.z})},
                                 {std::max({a.x,b.x,c.x}),std::max({a.y,b.y,c.y}),std::max({a.z,b.z,c.z})},&mayRemove);
   auto& patch=patches[patchHash];
   if(patch.revision==stamp&&patch.source.size()==3&&!memcmp(patch.source.data(),source,sizeof(source))){
    if(stats)++stats->patchHits;
    output.insert(output.end(),patch.output.begin(),patch.output.end());return;
   }
   if(stats)++stats->patchMisses;
   if(!mayRemove){
    patch.revision=stamp;patch.source.assign(source,source+3);patch.output=patch.source;
    output.insert(output.end(),source,source+3);return;
   }
   size_t patchStart=output.size();bool fullyKept=true;
   auto partition=fastPartition?lab::partitionSkinFast(a,b,c,pos,interpolate):lab::partitionSkin(a,b,c,pos,interpolate);
   if(stats){++stats->partitions;stats->polygons+=partition.size();}
   for(const auto& polygon:partition){
   std::vector<Vertex> kept;Vertex previous=polygon.back();float pd=world->removal(pos(previous));
   for(Vertex current:polygon){
    float cd=world->removal(pos(current));fullyKept=fullyKept&&cd<=0;
    if((pd<=0)!=(cd<=0))kept.push_back(interpolate(previous,current,pd/(pd-cd)));
    if(cd<=0)kept.push_back(current);previous=current;pd=cd;
   }
   for(size_t n=1;n+1<kept.size();++n){
    output.insert(output.end(),{kept[0],kept[n],kept[n+1]});
   }
   }
   if(fullyKept){output.resize(patchStart);output.insert(output.end(),source,source+3);}
   patch.revision=stamp;patch.source.assign(source,source+3);
   patch.output.assign(output.begin()+patchStart,output.end());
  };
  for(size_t i=0;i+2<batch.second.size();i+=3){
   const Vertex* vertices=batch.second.data()+i;
   Face face{batch.first,vertices[0],vertices[1],vertices[2],{}};
   std::vector<size_t> candidates;uint64_t localRevision=1469598103934665603ULL;
   for(size_t j=0;j<boxes.size();++j)if(overlap(face,boxes[j].first,boxes[j].second)){
    candidates.push_back(j);localRevision=(localRevision^boxRevisions[j])*1099511628211ULL;
   }
   if(candidates.empty()){output.insert(output.end(),vertices,vertices+3);continue;}
   uint64_t hash=uint64_t(batch.first);
   const auto* bytes=reinterpret_cast<const unsigned char*>(vertices);
   for(size_t j=0;j<3*sizeof(Vertex);++j)hash=(hash^bytes[j])*1099511628211ULL;
   auto& skin=skins[hash];
   if(skin.revision==localRevision&&skin.source.size()==3&&!memcmp(skin.source.data(),vertices,3*sizeof(Vertex))){
    if(stats)++stats->skinHits;
    output.insert(output.end(),skin.output.begin(),skin.output.end());continue;
   }
   if(stats)++stats->skinMisses;
   size_t start=output.size();
   carve(carve,vertices[0],vertices[1],vertices[2],0,candidates);
   skin.revision=localRevision;skin.source.assign(vertices,vertices+3);
   skin.output.assign(output.begin()+start,output.end());
  }
  whole.output=output;batch.second.swap(output);
 };
 const bool verifySkins=M_CheckParm((char*)"-verifyskinthreads")!=0;
 decltype(batches) originalBatches;
 decltype(batchCaches) originalCaches;
 if(verifySkins){originalBatches=batches;originalCaches=batchCaches;}
 std::vector<double> costs(profileMesh?jobs.size():0);
 if(M_CheckParm((char*)"-singlethreadskins"))for(int i=0;i<(int)jobs.size();++i)clipBatch(i);
 else if(profileMesh){
  frameParallelFor((int)jobs.size(),[&](int i){auto start=SDL_GetPerformanceCounter();clipBatch(i);costs[i]=1000.0*(SDL_GetPerformanceCounter()-start)/SDL_GetPerformanceFrequency();});

 }else frameParallelFor((int)jobs.size(),clipBatch);
 if(verifySkins){
  auto primaryCounts=counts;
  auto threaded=batches;
  // Assign values rather than map containers: jobs retain pointers to nodes.
  for(auto& batch:batches)batch.second=originalBatches.at(batch.first);
  for(auto& cache:batchCaches)cache.second=std::move(originalCaches.at(cache.first));
  for(int i=0;i<(int)jobs.size();++i)clipBatch(i);
  counts=std::move(primaryCounts);
  for(const auto& batch:batches){const auto& expected=threaded.at(batch.first);
   if(expected.size()!=batch.second.size()||(!expected.empty()&&memcmp(expected.data(),batch.second.data(),expected.size()*sizeof(Vertex))))
    I_Error("Parallel skin clipping differs from serial geometry");
  }
 }
 auto skinsEnd=profileMesh?SDL_GetPerformanceCounter():0;
 size_t rebuiltTiles=0,editedTiles=0;
 // Exact position keys, scoped to a single rebuilt tile. Never reuse field
 // values across tile boundaries or revisions. Direct-mapped collisions only
 // lose reuse; full key comparison prevents false hits.
 struct FieldEntry {
  std::array<uint32_t,3> key{};uint32_t generation=0;
  float original=0;lab::Vec smooth{};
  bool hasOriginal=false,hasGradient=false,validGradient=false;
 };
 constexpr size_t fieldSlots=16384;
 // The frame dispatcher joins before returning (also required by skin jobs).
 // Only immutable volume data and lane-private scratch/output enter workers.
 // Sector lookup and rubble tint stay on the calling thread; their engine
 // dependencies are deliberately not assumed thread safe.
 struct TileScratch {
  std::vector<FieldEntry> fields;
  uint32_t generation=0;
  size_t originalHits=0,originalMisses=0,gradientHits=0,gradientMisses=0;
 };
 constexpr int maxTileLanes=4;
 static std::array<TileScratch,maxTileLanes> tileScratch;
 for(auto& scratch:tileScratch){scratch.originalHits=scratch.originalMisses=scratch.gradientHits=scratch.gradientMisses=0;}
 struct TileJob {const lab::WorldTile* tile;Cached* cache;size_t weight;std::vector<Vertex> output;};
 std::vector<TileJob> tileJobs;
 size_t triangleWork=0;
 for(const auto& entry:world->tiles()){
  const auto& tile=entry.second;if(!tile.edited)continue;
  if(profileMesh)++editedTiles;
  auto& cache=cached[entry.first];if(!cache.id)cache.id=++nextSection;
  if(cache.revision==tile.revision)continue;
  size_t weight=0;for(const auto& chunk:tile.volume.chunks)weight+=chunk.triangles.size();
  triangleWork+=weight;
  // Discard stale replacement buffers before dispatch, as in the previous
  // serial rebuild. Avoid retaining both complete generations at once.
  cache.vertices.clear();
  tileJobs.push_back({&tile,&cache,weight,{}});
 }
 if(profileMesh)rebuiltTiles=tileJobs.size();
 auto applyTint=[](Vertex& v){
  auto tint=rubbleSurfaceColor(v.x,v.y,v.z);
  v.lampTint=0xff000000u|unsigned(tint[0]*255)|(unsigned(tint[1]*255)<<8)|(unsigned(tint[2]*255)<<16);
 };
 auto buildTile=[&](const lab::WorldTile& tile, std::vector<Vertex>& out,TileScratch& scratch,bool deferEngine,bool measure){
  if(fastVertices){
   if(scratch.fields.empty())scratch.fields.resize(fieldSlots);
   if(++scratch.generation==0){for(auto& e:scratch.fields)e.generation=0;++scratch.generation;}
  }
  auto fieldEntry=[&](lab::Vec p)->FieldEntry&{
   std::array<uint32_t,3> key;
   std::memcpy(&key[0],&p.x,4);std::memcpy(&key[1],&p.y,4);std::memcpy(&key[2],&p.z,4);
   uint64_t h=1469598103934665603ULL;
   for(auto k:key)h=(h^k)*1099511628211ULL;
   h^=h>>33;h*=0xff51afd7ed558ccdULL;h^=h>>33;
   auto& e=scratch.fields[size_t(h)&(fieldSlots-1)];
   if(e.generation!=scratch.generation||e.key!=key){e=FieldEntry{};e.key=key;e.generation=scratch.generation;}
   return e;
  };
   auto originalAt=[&](lab::Vec p){
    if(!fastVertices){if(measure)++scratch.originalMisses;return tile.volume.field(p,true);}
    auto& e=fieldEntry(p);
    if(e.hasOriginal){if(measure)++scratch.originalHits;return e.original;}
    if(measure)++scratch.originalMisses;
    e.original=tile.volume.field(p,true);e.hasOriginal=true;return e.original;
   };
   auto smoothAt=[&](lab::Vec p,lab::Vec normal){
    auto gradientAt=[&](){
     auto field=[&](lab::Vec q){return tile.volume.field(q,false);};
     return lab::Vec{field(p+lab::Vec{1,0,0})-field(p-lab::Vec{1,0,0}),
         field(p+lab::Vec{0,1,0})-field(p-lab::Vec{0,1,0}),
         field(p+lab::Vec{0,0,1})-field(p-lab::Vec{0,0,1})};
    };
    if(!fastVertices){if(measure)++scratch.gradientMisses;auto g=gradientAt();return lab::length(g)>.001f?lab::normalized(g):normal;}
    auto& e=fieldEntry(p);
    if(!e.hasGradient){
     if(measure)++scratch.gradientMisses;
     auto g=gradientAt();e.validGradient=lab::length(g)>.001f;
     if(e.validGradient)e.smooth=lab::normalized(g);
     e.hasGradient=true;
    }else if(measure)++scratch.gradientHits;
    // A degenerate gradient uses THIS triangle's normal, not a cached face normal.
    return e.validGradient?e.smooth:normal;
   };
   for(const auto& chunk:tile.volume.chunks)for(const auto& triangle:chunk.triangles){
    if(!triangle.damaged)continue;
    // The mesh is the zero set of the excavated field, whose samples never
    // exceed the original field. Its triangles therefore already lie inside
    // the original solid. Re-clipping near-zero rim vertices at large map
    // coordinates amplified float error into holes on shallow, slanted cuts.
    // Drop wholly unchanged faces; retain complete triangles at crater rims.
    float originals[3]={originalAt(triangle.a),originalAt(triangle.b),originalAt(triangle.c)};
    float exposed=std::max({originals[0],originals[1],originals[2]});
    if(exposed<=lab::excavationEpsilon)continue;
    auto midpoint=(triangle.a+triangle.b+triangle.c)*(1.f/3);
    const unsigned mode=deferEngine?MODE_ROCK:sectorMode(R_PointInSubsector((fixed_t)(midpoint.x*FRACUNIT),(fixed_t)(midpoint.y*FRACUNIT))->sector)|MODE_ROCK;
    // Orthonormal face coordinates preserve texel size even on steep cuts.
    // Dominant-axis projection compressed the texture into bands there.
    auto normal=lab::normalized(triangle.normal);
    lab::Vec reference=std::abs(normal.z)>.75f?lab::Vec{1,0,0}:lab::Vec{0,0,1};
    auto texU=lab::normalized(lab::cross(reference,normal));
    auto texV=lab::cross(normal,texU);
    auto vertex=[&](lab::Vec p,float original){
     Vertex v{};v.x=p.x;v.y=p.y;v.z=p.z;v.mode=mode;
     auto smooth=smoothAt(p,normal);
     v.red=std::abs(smooth.x);v.green=std::abs(smooth.y);v.blue=std::abs(smooth.z);
     if(!deferEngine)applyTint(v);
     v.u=lab::dot(p,texU);v.v=lab::dot(p,texV);
     float facet=.82f+.10f*std::abs(smooth.z);
     v.light=facet*(.58f+.42f*std::min(1.f,std::max(0.f,fastVertices?original:originalAt(p))/1.5f));
     return v;
    };
    Vertex a=vertex(triangle.a,originals[0]),b=vertex(triangle.b,originals[1]),c=vertex(triangle.c,originals[2]);
    excavationNormal(a,b,c);out.insert(out.end(),{a,b,c});
   }
 };
 // Skip dispatch for small workloads. A fixed number of lanes bounds scratch
 // allocation even when the engine has a much larger worker pool. Schedule
 // larger tile meshes first, greedily assigning to the lightest lane.
 const bool dispatchTiles=parallelTiles&&tileJobs.size()>=4&&triangleWork>=4096;
 int tileLanes=dispatchTiles?maxTileLanes:(tileJobs.empty()?0:1);
 auto buildStart=profileMesh?SDL_GetPerformanceCounter():0;
 if(dispatchTiles){
  std::vector<size_t> order;order.reserve(tileJobs.size());
  for(size_t i=0;i<tileJobs.size();++i)order.push_back(i);
  std::stable_sort(order.begin(),order.end(),[&](size_t a,size_t b){return tileJobs[a].weight>tileJobs[b].weight;});
  std::array<std::vector<size_t>,maxTileLanes> lanes;
  std::array<size_t,maxTileLanes> weights{};
  for(size_t i:order){size_t lane=size_t(std::min_element(weights.begin(),weights.end())-weights.begin());lanes[lane].push_back(i);weights[lane]+=std::max(size_t(1),tileJobs[i].weight);}
  frameParallelFor(tileLanes,[&](int lane){
   for(size_t i:lanes[lane]){auto& job=tileJobs[i];buildTile(*job.tile,job.output,tileScratch[lane],true,profileMesh);}
  });
 }else for(auto& job:tileJobs)buildTile(*job.tile,job.output,tileScratch[0],false,profileMesh);
 auto buildEnd=profileMesh?SDL_GetPerformanceCounter():0;
 size_t originalHits=0,originalMisses=0,gradientHits=0,gradientMisses=0,scratchBytes=0;
 if(profileMesh)for(const auto& scratch:tileScratch){originalHits+=scratch.originalHits;originalMisses+=scratch.originalMisses;gradientHits+=scratch.gradientHits;gradientMisses+=scratch.gradientMisses;scratchBytes+=scratch.fields.capacity()*sizeof(FieldEntry);}
 // Compare only the pure worker computation, without replaying engine calls.
 // Main-thread finalization is exercised by complete serial/parallel fixtures.
 if(dispatchTiles&&verifyTiles)for(const auto& job:tileJobs){
  std::vector<Vertex> expected;
  buildTile(*job.tile,expected,tileScratch[0],true,false);
  if(expected.size()!=job.output.size()||(!expected.empty()&&memcmp(expected.data(),job.output.data(),expected.size()*sizeof(Vertex))))
   I_Error("Parallel solid replacement differs from serial geometry");
 }
 auto verifyEnd=profileMesh?SDL_GetPerformanceCounter():0;
 // Publish in original map order. Neither section IDs nor triangle ordering
 // depend on worker completion order. Empty replacements retain no material.
 for(auto& job:tileJobs){
  if(dispatchTiles)for(size_t i=0;i+2<job.output.size();i+=3){
   auto midpoint=(pos(job.output[i])+pos(job.output[i+1])+pos(job.output[i+2]))*(1.f/3);
   unsigned mode=sectorMode(R_PointInSubsector((fixed_t)(midpoint.x*FRACUNIT),(fixed_t)(midpoint.y*FRACUNIT))->sector);
   for(size_t j=i;j<i+3;++j){job.output[j].mode|=mode;applyTint(job.output[j]);}
  }
  if(!job.output.empty())job.cache->vertices[concrete]=std::move(job.output);
  job.cache->revision=job.tile->revision;
 }
 auto tilesEnd=profileMesh?SDL_GetPerformanceCounter():0;
 // Add replacements after clipping ALL tiles; otherwise later boxes would
 // clip the replacement meshes of earlier neighbours.
 std::map<int,size_t> finalSizes;
 for(const auto& entry:world->tiles())if(entry.second.edited)
  for(const auto& batch:cached[entry.first].vertices)finalSizes[batch.first]+=batch.second.size();
 const bool reuse=finalSizes.size()==1&&finalSizes.begin()->first==concrete&&batches[concrete].empty()&&!M_CheckParm((char*)"-nocachedassembly");
 size_t cursor=0;
 if(reuse){
  auto& out=batches[concrete];out.swap(solidAssembly.vertices);
  out.resize(finalSizes.begin()->second);
  solidAssembly.material=concrete;solidAssembly.active=true;
 }else{
  solidAssembly.vertices.clear();solidAssembly.ranges.clear();
  for(const auto& size:finalSizes){auto& out=batches[size.first];out.reserve(out.size()+size.second);}
 }
 const bool verifyAssembly=M_CheckParm((char*)"-verifyassembly")!=0;
 for(const auto& entry:world->tiles())if(entry.second.edited)
  for(const auto& batch:cached[entry.first].vertices){
   auto& out=batches[batch.first];const auto& tile=cached[entry.first];
   size_t first=reuse?cursor:out.size(),count=batch.second.size();
   if(count)vertexSections[&out].push_back({tile.id,first,count,tile.revision});
   if(reuse){
    auto prior=solidAssembly.ranges.find(tile.id);
    if(prior==solidAssembly.ranges.end()||prior->second.first!=first||prior->second.count!=count||prior->second.revision!=tile.revision)
     std::copy(batch.second.begin(),batch.second.end(),out.begin()+first);
    solidAssembly.ranges[tile.id]={first,count,tile.revision};cursor+=count;
    if(verifyAssembly)for(size_t i=0;i<count;++i){
     Vertex actual=out[first+i],expected=batch.second[i];
     actual.lightMask[0]=actual.lightMask[1]=expected.lightMask[0]=expected.lightMask[1]=0;
     if(memcmp(&actual,&expected,sizeof(Vertex)))I_Error("Retained concrete differs from rebuilt assembly");
    }
   }else out.insert(out.end(),batch.second.begin(),batch.second.end());
  }
 if(profileMesh){
  auto end=SDL_GetPerformanceCounter();double scale=1000.0/SDL_GetPerformanceFrequency();
  double total=(end-meshStart)*scale;
  if(lastReportLevel!=r_levelserial||lastReportTic<0||gametic<lastReportTic||
     (gametic!=lastReportTic&&(total>=8.||gametic-lastReportTic>=TICRATE))){
   lastReportLevel=r_levelserial;lastReportTic=gametic;
   SkinCounts sums{};for(const auto& c:counts){sums.wholeHits+=c.wholeHits;sums.skinHits+=c.skinHits;sums.skinMisses+=c.skinMisses;sums.patchHits+=c.patchHits;sums.patchMisses+=c.patchMisses;sums.partitions+=c.partitions;sums.polygons+=c.polygons;}
   fprintf(stderr,"SOLID skins tic %d leveltic %d cuts %zu fast %d verify_threads %d boxes_ms %.3f skins_ms %.3f tiles_ms %.3f append_ms %.3f edited_tiles %zu rebuilt_tiles %zu whole_hits %zu skin_hits %zu skin_misses %zu patch_hits %zu patch_misses %zu partitions %zu polygons %zu\n",
    gametic,leveltime,world->cutCount(),int(fastPartition),int(verifySkins),(boxesEnd-meshStart)*scale,(skinsEnd-boxesEnd)*scale,(tilesEnd-skinsEnd)*scale,(end-tilesEnd)*scale,
    editedTiles,rebuiltTiles,sums.wholeHits,sums.skinHits,sums.skinMisses,sums.patchHits,sums.patchMisses,sums.partitions,sums.polygons);
   fprintf(stderr,"SOLID vertex reuse tic %d leveltic %d enabled %d original_hits %zu original_misses %zu gradient_hits %zu gradient_misses %zu scratch_bytes %zu\n",
    gametic,leveltime,int(fastVertices),originalHits,originalMisses,gradientHits,gradientMisses,scratchBytes);
   fprintf(stderr,"SOLID tile parallel tic %d leveltic %d enabled %d dispatched %d verify %d lanes %d jobs %zu triangles %zu build_ms %.3f verify_ms %.3f finalize_ms %.3f scratch_bytes %zu\n",gametic,leveltime,int(parallelTiles),int(dispatchTiles),int(verifyTiles),tileLanes,tileJobs.size(),triangleWork,(buildEnd-buildStart)*scale,(verifyEnd-buildEnd)*scale,(tilesEnd-verifyEnd)*scale,scratchBytes);
   // Report only the slowest job, not every material. Worker times overlap.
   if(!costs.empty()){auto it=std::max_element(costs.begin(),costs.end());size_t i=size_t(it-costs.begin());if(*it>.2)fprintf(stderr,"SOLID skins slow_material %d source %zu output %zu ms %.3f\n",jobs[i].batch->first,jobs[i].cache->whole.source.size(),jobs[i].batch->second.size(),*it);}
  }
 }
}

