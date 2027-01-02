uniform sampler2D u_DiffuseMap;

uniform int       u_AlphaTest;

varying vec3      var_Dist;
varying vec3      var_Normal;
varying vec4      var_Color;


void main()
{
	// the light lies on the surface, whichever way that faces: the blob by the
	// distance along it, and a fade by the distance from it
	vec3 normal = normalize(var_Normal);
	float height = dot(var_Dist, normal);
	float across = length(var_Dist - normal * height);
	vec4 color = texture2D(u_DiffuseMap, vec2(0.5 + across, 0.5));
	vec4 light = var_Color * clamp(2.0 * (1.0 - abs(height)), 0.0, 1.0);

	float alpha = color.a * light.a;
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
	
	gl_FragColor.rgb = color.rgb * light.rgb;
	gl_FragColor.a = alpha;
}
