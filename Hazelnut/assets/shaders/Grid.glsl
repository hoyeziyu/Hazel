// Editor grid (XZ plane)

#type vertex
#version 330 core
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec2 a_TexCoord;

out vec2 v_TexCoord;

uniform mat4 u_ViewProjection;
uniform mat4 u_Transform;

void main()
{
	gl_Position = u_ViewProjection * u_Transform * vec4(a_Position, 1.0);
	v_TexCoord = a_TexCoord;
}

#type fragment
#version 330 core
layout(location = 0) out vec4 color;

in vec2 v_TexCoord;

uniform float u_GridScale;
uniform float u_GridSize;

void main()
{
	vec2 uv = v_TexCoord * u_GridScale;
	vec2 derivative = max(fwidth(uv), vec2(1e-5));
	// One pixel covering many cells turns the old grid into solid black bands.
	float density = max(derivative.x, derivative.y);
	float fade = 1.0 - smoothstep(0.25, 0.8, density);

	vec2 pixelDistance = abs(fract(uv - 0.5) - 0.5) / derivative;
	// The editor still passes the old 0.02 width. Treat values below half a pixel as "one pixel".
	float pixelWidth = u_GridSize < 0.5 ? 1.1 : u_GridSize;
	float line = 1.0 - smoothstep(pixelWidth * 0.65, pixelWidth * 1.25, min(pixelDistance.x, pixelDistance.y));
	float alpha = line * fade * 0.75;
	if (alpha < 0.02)
		discard;

	color = vec4(vec3(0.65), alpha);
}
