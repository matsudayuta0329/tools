#pragma once
namespace viewer {
inline constexpr char shader[] = R"(
cbuffer Params : register(b0) {
    row_major float4x4 transform;
    float4 centerRadius, eyeMode, viewport, scroll, options, pointColor, diffuse;
};
static const int layerLimit = 20;
Texture2D albedo[layerLimit] : register(t0);
SamplerState wrapSampler : register(s0);
struct Input { float3 position:POSITION; float3 normal:NORMAL; float3 uv:TEXCOORD0; float4 color:COLOR; float hasUV:TEXCOORD1; };
struct Output { float4 position:SV_POSITION; float3 normal:NORMAL; float3 uv:TEXCOORD0; float4 color:COLOR; float3 world:TEXCOORD1; float hasUV:TEXCOORD2; float2 pointCoord:TEXCOORD3; };
Output VS(Input v) {
    Output o=(Output)0;
    float3 p=(v.position-centerRadius.xyz)/centerRadius.w;
    o.position=mul(float4(viewport.z>0.5?float3(v.uv.xy,0):p,1),transform);
    if(viewport.z>0.5 && v.hasUV<0.5) o.position=float4(3,3,3,1);
    o.normal=v.normal; o.uv=v.uv; o.color=v.color; o.world=p; o.hasUV=v.hasUV;
    return o;
}
[maxvertexcount(4)]
void GS(point Output input[1],inout TriangleStream<Output> stream) {
    float2 corners[4]={float2(-1,-1),float2(-1,1),float2(1,-1),float2(1,1)};
    for(int i=0;i<4;i++) {
        Output o=input[0]; o.pointCoord=corners[i];
        o.position.xy+=corners[i]*options.z/viewport.xy*o.position.w;
        o.position.z-=0.0001*o.position.w;
        stream.Append(o);
    }
}
float4 PS(Output v):SV_TARGET {
    if(options.w>0.5 && dot(v.pointCoord,v.pointCoord)>1) discard;
    float3 color;
    if(options.w==1) {
        if(viewport.z>0.5 && eyeMode.w>2.5) {
            float brightness=0;
            if(options.y>0.5 && all(v.uv.xy>=0) && all(v.uv.xy<=1)) {
                float4 bg=albedo[0].SampleLevel(wrapSampler,float2(v.uv.x,1-v.uv.y),0);
                brightness=dot(bg.rgb,float3(0.299,0.587,0.114))*bg.a;
            }
            if(brightness<0.5) return float4(0.35,0.92,1,1);
        }
        return float4(0.05,0.07,0.10,1);
    }
    if(options.w>1.5) color=pointColor.rgb;
    else if(eyeMode.w<0.5) {
        float3 n=normalize(v.normal);
        float light=0.42+0.24*abs(dot(n,normalize(float3(0.4,0.8,0.6))));
        float fresnel=pow(1-abs(dot(n,normalize(eyeMode.xyz-v.world))),3);
        color=(light+0.22*fresnel).xxx;
    } else if(eyeMode.w<1.5) {
        if(v.hasUV<0.5) color=float3(1,0,1);
        else {
            float2 uv=(v.uv.xy+scroll.xy*scroll.z)*scroll.w;
            float2 grid=abs(frac(uv-0.5)-0.5)/max(fwidth(uv),0.001);
            float gridLine=1-saturate(min(grid.x,grid.y));
            float checker=fmod(abs(floor(uv.x)+floor(uv.y)),2);
            color=lerp(lerp(float3(0.15,0.24,0.32),float3(0.42,0.65,0.73),checker),float3(0.9,0.96,1),gridLine);
        }
    } else if(eyeMode.w>2.5) {
        float4 texel=1;
        if(options.y>0.5 && v.hasUV>0.5) {
            float2 uv=float2(v.uv.x,1-v.uv.y);
            texel=albedo[0].Sample(wrapSampler,uv);
            // Composite in premultiplied form, then restore straight alpha for the blend state.
            texel.rgb*=texel.a;
            [unroll] for(int i=1;i<layerLimit;++i) {
                if(i<options.y) {
                    float4 layer=albedo[i].Sample(wrapSampler,uv);
                    texel=float4(layer.rgb*layer.a,layer.a)+texel*(1-layer.a);
                }
            }
            texel.rgb/=max(texel.a,0.00001);
        }
        float4 result=diffuse*texel;
        clip(result.a-0.01);
        return result;
    } else color=v.color.rgb;
    return float4(color,options.x);
}
)";
}
