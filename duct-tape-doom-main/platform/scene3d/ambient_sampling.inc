/* Included inside namespace doom3d; shared by the engine and the data-free fixture. */
// Full and partial ambient bakes share identical sample anchors, seeds and
// interpolation. Only a rectangle of coarse flat samples plus its one-block
// halo is allocated for a partial job; wall strips are sampled as before.
void sampleAmbientRegion(const BakeMap &map,bool hasSky,const std::vector<uint8_t> &skyFlats,const std::array<int,4> &bounds,
    const std::vector<uint8_t> *cells,const std::vector<uint8_t> *strips,
    const AmbientDispatch &dispatch,const AmbientFlatWrite &flatWrite,const AmbientWallWrite &wallWrite) {
    using Value=std::array<float,2>;
    const int step=std::max(1,(int)std::lround(8/mapCell));
    const int blocksX=(mapWidth+step-1)/step,blocksY=(mapHeight+step-1)/step;
    if(bounds[2]>=bounds[0]&&bounds[3]>=bounds[1]) {
        const int bx0=std::max(0,(int)std::floor((bounds[0]-step/2)/(float)step));
        const int by0=std::max(0,(int)std::floor((bounds[1]-step/2)/(float)step));
        const int bx1=std::min(blocksX-1,(int)std::floor((bounds[2]-step/2)/(float)step)+1);
        const int by1=std::min(blocksY-1,(int)std::floor((bounds[3]-step/2)/(float)step)+1);
        const int width=bx1-bx0+1,height=by1-by0+1;
        std::vector<std::array<Value,2>> samples((size_t)width*height);
        std::vector<int> sampleSector((size_t)width*height,noSector);
        std::vector<uint8_t> needed;
        if(cells) {
            needed.assign((size_t)width*height,0);
            for(int y=bounds[1];y<=bounds[3];++y)for(int x=bounds[0];x<=bounds[2];++x) {
                size_t i=(size_t)y*mapWidth+x;
                if(!((*cells)[i]&ambientRelightBit)||seamCells[i].own==noSector)continue;
                int x0=(int)std::floor((x-step/2)/(float)step),y0=(int)std::floor((y-step/2)/(float)step);
                for(int k=0;k<4;++k) {
                    int bx=x0+(k&1),by=y0+(k>>1);
                    if(bx>=bx0&&bx<=bx1&&by>=by0&&by<=by1)needed[(size_t)(by-by0)*width+bx-bx0]=1;
                }
            }
        }
        auto flatSample=[&](int sector,int x,int y,bool ceiling) -> Value {
            if(skyFlats[sector]&(ceiling?2:1))return {0.f,1.f};
            const BakeSector &s=map.sectors[sector];
            const float normal[3]={0,0,ceiling?-1.f:1.f};
            return gatherSkyAccess(map,hasSky,sector,mapOrigin[0]+(x+.5f)*mapCell,mapOrigin[1]+(y+.5f)*mapCell,
                ceiling?s.ceiling-1:s.floor+1,normal,(uint32_t)(y*mapWidth+x)*2+ceiling);
        };
        dispatch(height,[&](int row) {
            int by=by0+row;
            for(int bx=bx0;bx<=bx1;++bx) {
                int x=std::min(bx*step+step/2,mapWidth-1),y=std::min(by*step+step/2,mapHeight-1);
                size_t b=(size_t)row*width+bx-bx0;
                if(cells&&!needed[b])continue;
                int sector=seamCells[(size_t)y*mapWidth+x].own;
                sampleSector[b]=sector;if(sector==noSector)continue;
                for(int ceiling=0;ceiling<2;++ceiling)samples[b][ceiling]=flatSample(sector,x,y,ceiling!=0);
            }
        });
        dispatch(bounds[3]-bounds[1]+1,[&](int row) {
            int y=bounds[1]+row;
            for(int x=bounds[0];x<=bounds[2];++x) {
                size_t i=(size_t)y*mapWidth+x;int sector=seamCells[i].own;
                if(sector==noSector||(cells&&!((*cells)[i]&ambientRelightBit)))continue;
                float gx=(x-step/2)/(float)step,gy=(y-step/2)/(float)step;
                int x0=(int)std::floor(gx),y0=(int)std::floor(gy);float fx=gx-x0,fy=gy-y0;
                Value sum[2]={};float total=0;
                for(int k=0;k<4;++k) {
                    int bx=x0+(k&1),by=y0+(k>>1);
                    if(bx<bx0||bx>bx1||by<by0||by>by1)continue;
                    size_t b=(size_t)(by-by0)*width+bx-bx0;if(sampleSector[b]!=sector)continue;
                    float w=((k&1)?fx:1-fx)*((k>>1)?fy:1-fy)+1e-4f;
                    for(int ceiling=0;ceiling<2;++ceiling)for(int c=0;c<2;++c)sum[ceiling][c]+=samples[b][ceiling][c]*w;
                    total+=w;
                }
                for(int ceiling=0;ceiling<2;++ceiling) {
                    Value value;
                    if(total>0)for(int c=0;c<2;++c)value[c]=sum[ceiling][c]/total;
                    else value=flatSample(sector,x,y,ceiling!=0);
                    flatWrite(i,ceiling!=0,packSkyAccess(value[0],value[1]));
                }
            }
        });
    }
    std::vector<int> order;order.reserve(bakeOrder.size());
    for(int index:bakeOrder)if(!strips||((*strips)[index]&ambientRelightBit))order.push_back(index);
    dispatch((int)order.size(),[&](int n) {
        int index=order[n];const BakeStrip &strip=bakeStrips[index];
        int columns=(strip.width+step-1)/step,rows=(strip.height+step-1)/step;
        std::vector<Value> coarse((size_t)columns*rows);
        const float normal[3]={strip.dy,-strip.dx,0};
        const WallSkyDirections directions=hasSky?wallSkyDirections(normal):WallSkyDirections{};
        for(int cy=0;cy<rows;++cy)for(int cx=0;cx<columns;++cx) {
            int column=std::min(cx*step+step/2,strip.width-1),row=std::min(cy*step+step/2,strip.height-1);
            float along=std::clamp((column+.5f)/strip.scale,.5f,strip.length-.5f);
            float z=std::min(strip.low+(row+.5f)/strip.scale,strip.high);
            coarse[(size_t)cy*columns+cx]=gatherWallSkyAccess(map,hasSky,strip.sector,
                strip.ax+strip.dx*along+strip.dy*.5f,strip.ay+strip.dy*along-strip.dx*.5f,z,
                normal,(uint32_t)index*7919u+cy*131u+cx,directions);
        }
        // The last coarse anchor may be clamped to the strip edge. Use
        // its actual position for sky reconstruction, not a fictitious
        // uniformly spaced endpoint. Leave legacy AO interpolation intact.
        auto skyCoordinate=[step](float original,int cell,int extent,int count) {
            if(count<=1)return original;
            const int penultimate=(count-2)*step+step/2;
            const int last=std::min((count-1)*step+step/2,extent-1);
            if(last<penultimate+step&&cell>=penultimate)
                return count-2.f+std::clamp((cell-penultimate)/(float)std::max(1,last-penultimate),0.f,1.f);
            return original;
        };
        for(int row=0;row<strip.height;++row)for(int column=0;column<strip.width;++column) {
            float gx=std::clamp((column-step/2)/(float)step,0.f,columns-1.f),gy=std::clamp((row-step/2)/(float)step,0.f,rows-1.f);
            int x0=std::min((int)gx,columns-1),y0=std::min((int)gy,rows-1),x1=std::min(x0+1,columns-1),y1=std::min(y0+1,rows-1);
            float fx=gx-x0,fy=gy-y0;Value value;
            value[1]=(coarse[(size_t)y0*columns+x0][1]*(1-fx)+coarse[(size_t)y0*columns+x1][1]*fx)*(1-fy)+
                     (coarse[(size_t)y1*columns+x0][1]*(1-fx)+coarse[(size_t)y1*columns+x1][1]*fx)*fy;
            gx=skyCoordinate(gx,column,strip.width,columns);gy=skyCoordinate(gy,row,strip.height,rows);
            x0=(int)gx;y0=(int)gy;x1=std::min(x0+1,columns-1);y1=std::min(y0+1,rows-1);
            fx=gx-x0;fy=gy-y0;
            value[0]=(coarse[(size_t)y0*columns+x0][0]*(1-fx)+coarse[(size_t)y0*columns+x1][0]*fx)*(1-fy)+
                     (coarse[(size_t)y1*columns+x0][0]*(1-fx)+coarse[(size_t)y1*columns+x1][0]*fx)*fy;
            wallWrite(index,column,row,packSkyAccess(value[0],value[1]));
        }
    });
}
