// The height for the Nanite displacement: (height in m + .15)/.20.
float3 mc = Macro.SampleLevel(MacroSampler, float2((P.x+98)/196, -(P.y+98)/196), 0).rgb;
float a = mc.r > .5 ? .64577182 : 0; float2 off = mc.r > .5 ? float2(7.3, 3.1) : 0; float2 q = float2(P.x*cos(a)-P.y*sin(a), P.x*sin(a)+P.y*cos(a)); q = (q+off)/26;
float4 h = Height.SampleLevel(HeightSampler, float2(q.x, -q.y), 1); float cover = lerp(-.05, .09, mc.g); float gr = Gravel.SampleLevel(GravelSampler, float2(P.x/2, -P.y/2), 2).r;
const float HK = 1;
float rock = -.16+.16*h.r, sand = min(-.12+.17*h.g+cover, -.0005); return saturate((max(rock, sand)*HK+gr*.013+.15)/.20);
