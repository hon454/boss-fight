// Slabs and sand: the port of the floor material of the Blender scene. P is the place in m in Blender axes, PX and PY its screen derivatives.
// With DRIFT, the sand lies as high as the mesh of build_arena_drifts.py, Z in m, with its normal Ng. Where it is thin the slab shows through.
// With WALLS, the displacement stands the edges of the slabs up. Z is the height in m. The steep pixels get the rock from the side.
struct F {
  float2 gx, gy;
  float4 G(Texture2D t, SamplerState s, float2 uv, float k) { k *= View.MaterialTextureDerivativeMultiply; return t.SampleGrad(s, float2(uv.x, -uv.y), float2(gx.x, -gx.y)*k, float2(gy.x, -gy.y)*k); }
  float sm(float x, float a, float b) { float t = saturate((x-a)/(b-a)); return t*t*(3-2*t); }
  float2 sl(float2 n) { n = n*2-1.00392; return -n/sqrt(max(.04, 1-dot(n, n))); }
  float2 rot(float2 p, float a) { return float2(p.x*cos(a)-p.y*sin(a), p.x*sin(a)+p.y*cos(a)); }
};
F f; f.gx = PX; f.gy = PY;
#define NZ(size) f.G(Noise, NoiseSampler, P/(16*(size))+(size)*.37, 1/(16*(size)))
float3 mc = f.G(Macro, MacroSampler, (P+98)/196, 1/196.).rgb;
float a = mc.r > .5 ? .64577182 : 0; float2 off = mc.r > .5 ? float2(7.3, 3.1) : 0;
float2 q = (f.rot(P, a)+off)/26; F g; g.gx = f.rot(PX, a)/26; g.gy = f.rot(PY, a)/26;
float4 h4 = g.G(Height, HeightSampler, q, 1), s4 = g.G(Slope, SlopeSampler, q, 1);
float rock = -.16+.16*h4.r, loc = -.12+.17*h4.g, dist = 2*h4.b-1, val = h4.a, cover = lerp(-.05, .09, mc.g);
float2 srock = f.rot(f.sl(s4.rg), -a), ssand = f.rot(f.sl(s4.ba), -a);
float4 n3 = NZ(3.1), n1 = NZ(.75), n2 = NZ(.16), n05 = NZ(.05);
float pk = f.sm(n3.a, .46, .54); float2 uA = (f.rot(P, .8)+float2(.7, .3))/3.4, uB = (f.rot(P, 3.9)+float2(1.9, .9))/4.3; F ga, gb; ga.gx = f.rot(PX, .8)/3.4; ga.gy = f.rot(PY, .8)/3.4; gb.gx = f.rot(PX, 3.9)/4.3; gb.gy = f.rot(PY, 3.9)/4.3;
float4 rc = lerp(ga.G(Face, FaceSampler, uA, 1), gb.G(Face, FaceSampler, uB, 1), pk);
float2 sf = lerp(f.rot(f.sl(ga.G(FaceSlope, FaceSlopeSampler, uA, 1).rg), -.8), f.rot(f.sl(gb.G(FaceSlope, FaceSlopeSampler, uB, 1).rg), -3.9), pk);
float rockh = rock+(rc.a-.55)*.016+(n05.g-.5)*.004; srock += sf*.42;
float patchy = lerp(.30, 1, f.sm(n3.r+.16*f.sm(-abs(dist), -.30, 0), .40, .62)), keep = f.sm(patchy, .15, .75);
float4 gr = f.G(Gravel, GravelSampler, P/2, .5); float2 sg = f.sl(f.G(GravelSlope, GravelSlopeSampler, P/2, .5).rg);
// Few stones lie on the slabs and in their shallow chips: those with a high value of their own. The blurred copy of the stones, 1.6 cm wide or more, darkens the ground around them.
float4 gb_ = f.G(Gravel, GravelSampler, P/2, .5*max(1, .016/max(length(PX), length(PY)))); float chip = f.sm(rock, -.06, -.03), pick = f.sm(gr.b, .80, .86);
float few = keep*pick, some = keep*lerp(1, pick, chip), foot = lerp(1, .5, f.sm(gb_.g, .02, .45)*f.sm(gb_.b/max(gb_.g, .02), .78, .86)*keep*chip), side_ = lerp(1, .5, f.sm(length(sg), .12, .8));
#if DRIFT
float s_ = Z-.10*f.sm(n1.r*.5+n2.r*.5, .34, .66);
#else
float s_ = min(loc+cover, -.0005);
#endif
float sandh = s_+(n2.r-.5)*.014+(n05.r-.5)*.003, grav = gr.r*.026*keep; ssand += sf*.12+sg*some*lerp(.7, 1, chip);
float on = f.sm(rockh-sandh+(n05.b-.5)*.012, -.0015, .0030), H = max(rockh, sandh)+grav*lerp(1, .25, on);
#if WALLS
float z = Z-.012;   // the centre of the displacement lies 1.2 cm under the zero of the heights
// Far off, the footprint of a pixel is longer than a wall is wide and flattens its slope: the limits go down with it.
float away = f.sm(max(length(PX), length(PY)), .008, .05);
// Steep in the texture, or off the height that the texture has here: the triangles make a wall wider than its line in the texture.
float wall = max(f.sm(length(f.sl(s4.rg)), lerp(.6, .2, away), lerp(1.6, .6, away))*f.sm(rock-s_, -.01, 0), f.sm(abs(z-max(rock, s_)-gr.r*.013), .006, .016));
on = max(on, wall); H = lerp(H, z, wall);
#endif
// Color. The loose sand is damp and dark along the edges of the slabs, not in the heaps of DRIFT.
float damp = DRIFT ? -1 : dist;
float3 r_ = rc.rgb; float lum = dot(r_, float3(.2126, .7152, .0722)); r_ = lerp(lum.xxx, r_, .62)*1.12; r_ *= lerp(float3(.40, .355, .325), float3(1, .895, .79), val);
r_ *= lerp(1, float3(.58, .55, .52), .55*f.sm(n1.r, .40, .66)); r_ *= lerp(1, float3(1.55, 1.48, 1.38), .55*f.sm(-dist, -.09, 0)*f.sm(n2.g, .40, .60));
r_ *= lerp(1, float3(1.42, 1.38, 1.30), f.sm(-dist, -.42, -.05)*lerp(.15, .75, f.sm(n1.g, .34, .60)));
float3 sd = lerp(float3(.270, .198, .116), float3(.400, .298, .172), n3.b); sd *= lerp(1, float3(.62, .58, .54), .55*f.sm(n2.b, .35, .68)); sd *= lerp(float3(.86, .85, .84), float3(1.13, 1.12, 1.11), f.sm(n05.a, .35, .65));
sd *= lerp(1, float3(.60, .52, .44), .5*f.sm(n1.b, .48, .68)); sd = lerp(sd, float3(.095, .066, .040), .75*f.sm(n05.g, .60, .72));
sd *= lerp(1, float3(.26, .21, .175), f.sm(damp, -.24, -.02)*lerp(.40, .95, f.sm(n1.a, .30, .55)));
float3 bare = sd; sd = lerp(sd, lerp(float3(.085, .066, .052), float3(.46, .37, .275), gr.b*lerp(1, .7, chip))*lerp(1, side_, chip), gr.g*some);
float silt = .72*f.sm(-abs(damp+.06), -.26, 0)*f.sm(n1.g, .44, .62); sd = lerp(sd, float3(.085, .058, .036), silt); bare = lerp(bare, float3(.085, .058, .036), silt);
float veil = f.sm(.62*f.sm(sandh-rockh, -.011, 0)+.75*n2.b, .60, .86); veil = max(veil, .25*f.sm(n3.g, .64, .80)); r_ = lerp(r_, bare, veil);
r_ = lerp(r_, lerp(float3(.16, .125, .095), float3(.28, .225, .165), f.sm(gr.b, .82, 1))*side_, gr.g*few);
#if WALLS
float3 nw = float3(0, 0, 1);
[branch] if (wall > 0) {
  float2 sb = f.rot(f.sl(g.G(Slope, SlopeSampler, q, 6).rg), -a), w = pow(abs(sb)+.001, 3); w /= w.x+w.y; sb *= min(1, 1.3/max(length(sb), .01));
  // The derivatives leave the displacement out. The short side of the footprint on the flat ground is the size of a pixel on a wall.
  float px = sqrt(min(dot(PX, PX), dot(PY, PY))); F e; e.gx = float2(px, 0); e.gy = float2(0, px);
  float2 ux = float2(P.y, z), uy = float2(P.x, z)+float2(1.3, .9);
  float4 cx = e.G(Face, FaceSampler, ux/3.4, 1/3.4), cy = e.G(Face, FaceSampler, uy/3.4, 1/3.4);
  float3 tx = e.G(Facet, FacetSampler, ux/2.6, 1/2.6).rgb, ty = e.G(Facet, FacetSampler, uy/2.6, 1/2.6).rgb;
  float2 sx = f.sl(tx.rg)*.45+f.sl(e.G(FaceSlope, FaceSlopeSampler, ux/3.4, 1/3.4).rg)*.6, sy = f.sl(ty.rg)*.45+f.sl(e.G(FaceSlope, FaceSlopeSampler, uy/3.4, 1/3.4).rg)*.6;
  float3 side = cx.rgb*w.x+cy.rgb*w.y; side = lerp(dot(side, float3(.2126, .7152, .0722)).xxx, side, .62)*1.12; side *= lerp(float3(.40, .355, .325), float3(1, .895, .79), val)*(tx.b*w.x+ty.b*w.y)/.75;
  r_ = lerp(r_, side, wall);
  float3 gs = float3(w.y*sy.x, w.x*sx.x, w.x*sx.y+w.y*sy.y); nw = normalize(float3(-sb, 1)); nw = normalize(nw-gs+nw*dot(gs, nw));
}
foot = lerp(foot, 1, wall);
#endif
float3 c = lerp(sd, r_, on)*lerp(foot, 1, gr.g*few); c *= lerp(1, float3(.30, .25, .21), .80*f.sm(-H, .022, .085)); c *= lerp(1, float3(.56, .51, .47), .26*mc.b);
c = lerp(dot(c, float3(.2126, .7152, .0722)), c, .85)*float3(.69, .645, .63);   // darker than the Blender scene, less yellow: the shade is blue (spec Q-047)
float2 sl = lerp(ssand, srock+sg*few*1.1, on); float3 n = normalize(float3(-sl, 1));
#if WALLS
n = normalize(lerp(n, nw, wall*on));
#endif
// The sand that runs over the floor (spec Q-117). A little of it always drifts one way. A gust of the dragon's wind blows streaks of it outward: Wp is the
// place in the world in cm, and the other names are those of wind_field.py. The streaks stand on the flow: round the origin of the gust they are counted in
// turns, and twice as many from each doubling of the distance on, so they stay as wide. The sand fades with the wind from its height on, also where it is thickest.
float sand = 0;
[branch] if (Wave.w > 0) {
  #define SAND(u, v, size) Noise.SampleLevel(NoiseSampler, float2(u, v), log2(max(px_*1024/(size), 1)))
  const float PI2 = 6.2831853; float px_ = max(length(PX), length(PY));
  // Bends the streaks and frays the front: a clean ring reads as a shock wave. The front comes up to .07 s late (BFBossWindTest.cpp has it too).
  float4 bend = SAND(P.x/700, P.y/700, 700)-.5, fray = SAND(P.x/170+.3, P.y/170, 170)-.5;
  float2 e = float2(.87, .49); float u = dot(P, e), v = dot(P, float2(-e.y, e.x))+18*bend.g;
  sand = .18*min(Wave.w, 1.5)*f.sm(SAND((u-Time*2.2)/90, v/11, 11).r*.6+SAND((u-Time*3.4)/26, v/5, 5).g*.4, .50, .68);
  float4 place[4] = {Gust0Place, Gust1Place, Gust2Place, Gust3Place}, blow[4] = {Gust0Blow, Gust1Blow, Gust2Blow, Gust3Blow};
  for (int i = 0; i < 4; ++i) {
    float3 way = Wp-place[i].xyz; float d = max(length(way), 1), near = saturate(1-d/max(blow[i].w, 1)), t = place[i].w-d/Wave.x-.07*saturate(1.6*fray.r+.4);
    float up = saturate(t/Wave.y), down = saturate((t-Wave.y)/Wave.z);
    [branch] if (up > 0 && down < 1 && near > 0) {
      float speed = length(way.xy/d*(1-length(blow[i].xy))+blow[i].xy)*blow[i].z*near*near;
      // The way the air has made here since the front came by, in m: the sum of the two smooth steps.
      float went = .01*speed*(Wave.y*up*up*up*(1-.5*up)+Wave.z*down*(1-down*down*(1-.5*down)));
      float r = .01*length(way.xy), ring = log2(max(r, 1)), count = exp2(floor(ring)), part = frac(ring);
      // The bends are as wide in m everywhere but near the origin, where they would curl. from: the streaks do not start side by side, which makes rings.
      float turn = (atan2(way.y, way.x)+(1.6*bend.r+.8*fray.g)/max(r, 7))/PI2, from = r+14*fray.b;
      float wide = lerp(SAND((from-went)/90, turn*count, 11).r, SAND((from-went)/90, turn*count*2, 11).r, part);
      float fine = lerp(SAND((from-1.3*went)/36, turn*count*3, 4).g, SAND((from-1.3*went)/36, turn*count*6, 4).g, part);
      float2 out_ = way.xy/max(length(way.xy), 1)*float2(1, -1)*went; float heap = f.sm(SAND((P.x-.6*out_.x)/60, (P.y-.6*out_.y)/60, 60).b, .42, .60);
      // Two noises on top of each other are flatter than one, which makes rings too.
      float streak = .5+(.5*(wide+fine)-.5)/sqrt(part*part+(1-part)*(1-part));
      sand = 1-(1-sand)*(1-.85*saturate(speed/900)*smoothstep(0, 1, up)*(1-smoothstep(0, 1, down))*lerp(.15, 1, heap)*f.sm(streak, .43, .68));
    }
  }
}
c = lerp(c, float3(.44, .35, .24), sand); n = normalize(lerp(n, float3(0, 0, 1), .7*sand)); on *= 1-sand;
N = float3(n.x, -n.y, n.z);
#if DRIFT
N = normalize(float3(N.xy/N.z+Ng.xy/max(Ng.z, .2), 1));
#endif
R = lerp(.95, .82, on); return c;
