// Lays broken faces and cracks over the texture of the module, projected from three sides of the world. W is the world position in m, D the
// values of the instance: its size in m, how bare it is, a random number.
float sc = D.x, bare = D.y, rnd = D.z; float near_ = smoothstep(3, 12, sc), k = near_*lerp(.85, .5, smoothstep(28, 60, sc))*Bump;
float3 w = pow(abs(Ng), 4); w /= w.x+w.y+w.z; float3 o = W+frac(rnd*float3(21.3, 27.7, 34.1))*14;
float3 tx = Facet.SampleGrad(FacetSampler, float2(o.y, -o.z)/14, float2(WX.y, -WX.z)/14, float2(WY.y, -WY.z)/14).rgb, ty = Facet.SampleGrad(FacetSampler, float2(o.x, -o.z)/14, float2(WX.x, -WX.z)/14, float2(WY.x, -WY.z)/14).rgb, tz = Facet.SampleGrad(FacetSampler, float2(o.x, -o.y)/14, float2(WX.x, -WX.y)/14, float2(WY.x, -WY.y)/14).rgb;
#define SL(t) (-(t.xy*2-1.00392)/sqrt(max(.08, 1-dot(t.xy*2-1, t.xy*2-1))))
float2 a = SL(tx), b = SL(ty), c_ = SL(tz); float3 g = w.x*float3(0, a)+w.y*float3(b.x, 0, b.y)+w.z*float3(c_, 0);
N = normalize(Nw-k*(g-Nw*dot(g, Nw)));
float al = dot(w, float3(tx.b, ty.b, tz.b))/.75; float4 n = Noise.SampleGrad(NoiseSampler, (W.xy+W.z*float2(.7, .4))/80, (WX.xy+WX.z*float2(.7, .4))/80, (WY.xy+WY.z*float2(.7, .4))/80);
float3 c = BC*float3(.60, .52, .435)*lerp(float3(.72, .70, .70), float3(1.18, 1.10, 1), rnd);
c = lerp(c, float3(.27, .20, .125), smoothstep(.72, .96, Nw.z)*lerp(.25, .85, smoothstep(.35, .60, n.r))*(1-.72*bare)); c *= lerp(1, float3(.66, .62, .58), .7*bare);
c = lerp(c, float3(.25, .185, .115), .6*(1-smoothstep(1.2, 4.2, W.z+3*n.g))*smoothstep(-1, -.2, W.z)*(1-bare)); return c*lerp(1, al, near_);
