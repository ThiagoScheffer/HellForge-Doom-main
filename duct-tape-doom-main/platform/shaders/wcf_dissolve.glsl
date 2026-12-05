// Identical coverage in world, coverage and optical emission.
float wcfDissolveNoise(vec2 uv){uvec2 q=uvec2(ivec2(floor(uv)));uint h=q.x*0x9e3779b9u^q.y*0x85ebca6bu;h^=h>>16;h*=0x7feb352du;h^=h>>15;return float(h&65535u)/65535.;}
float wcfDissolveThreshold(float age){return smoothstep(.16,1.,age);}
vec3 wcfDissolveGlow(vec2 uv,float age){float edge=1.-smoothstep(0.,.12,abs(wcfDissolveNoise(uv)-wcfDissolveThreshold(age)));return mix(vec3(.42,.10,.85),vec3(1.,.80,1.5),edge)*(.45+.55*sin(age*3.14159265));}
