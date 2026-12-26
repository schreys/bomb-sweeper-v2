// One shader for everything: lit boxes in the 3D world, unlit rectangles for glow, particles and the HUD.
cbuffer Constants : register(b0)
{
	float4x4 ViewProj;
	float4 Light; // xyz = direction the light travels, w = 1 to enable lighting
};

struct VSInput
{
	float3 Position : POSITION;
	float3 Normal : NORMAL; // zero for unlit vertices
	float4 Color : COLOR;
};

struct PSInput
{
	float4 Position : SV_Position;
	float4 Color : COLOR;
};

PSInput VS(VSInput Input)
{
	PSInput Output;
	Output.Position = mul(float4(Input.Position, 1), ViewProj);
	float3 Color = Input.Color.rgb;
	if (Light.w > 0 && dot(Input.Normal, Input.Normal) > 0)
	{
		const float Diffuse = saturate(dot(normalize(Input.Normal), -Light.xyz));
		Color *= 0.38 + 0.8 * Diffuse;
	}
	Output.Color = float4(Color, Input.Color.a);
	return Output;
}

float4 PS(PSInput Input) : SV_Target
{
	return Input.Color;
}
