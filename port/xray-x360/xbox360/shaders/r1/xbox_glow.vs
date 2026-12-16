float4x4 m_WVP;
struct output_vertex { float4 position:POSITION; float4 color:COLOR0; float2 uv:TEXCOORD0; };
output_vertex main(float4 position:POSITION,float4 color:COLOR0,float2 uv:TEXCOORD0)
{
    output_vertex result;
    result.position=mul(m_WVP,position);result.color=color;result.uv=uv;
    return result;
}
