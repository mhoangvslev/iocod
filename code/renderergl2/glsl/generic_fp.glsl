uniform sampler2D u_DiffuseMap;

uniform int       u_AlphaTest;

uniform vec4      u_SceneFog;      // mode, near or density, far
uniform vec4      u_SceneFogColor;

varying vec2      var_DiffuseTex;

varying vec4      var_Color;


void main()
{
	vec4 color  = texture2D(u_DiffuseMap, var_DiffuseTex);

	float alpha = color.a * var_Color.a;
	if (u_AlphaTest == 1)
	{
		if (alpha == 0.0)
			discard;
	}
	else if (u_AlphaTest == 2)
	{
		if (alpha >= 0.5)
			discard;
	}
	else if (u_AlphaTest == 3)
	{
		if (alpha < 0.5)
			discard;
	}
	
	gl_FragColor.rgb = color.rgb * var_Color.rgb;
	gl_FragColor.a = alpha;

	if (u_SceneFog.x > 0.5)
	{
		float dist = 1.0 / gl_FragCoord.w;
		float fog = u_SceneFog.x < 1.5
			? clamp((dist - u_SceneFog.y) / (u_SceneFog.z - u_SceneFog.y), 0.0, 1.0)
			: 1.0 - exp(-u_SceneFog.y * dist);
		gl_FragColor.rgb = mix(gl_FragColor.rgb, u_SceneFogColor.rgb, fog);
	}
}
