shader_type canvas_item;
render_mode unshaded;

// Reconstruction filter for the smaller presentation window only.
// Preserve the full 4K sensor texture and raw captures.
void fragment() {
	vec2 span = fwidth(UV);
	vec3 color = vec3(0.);
	for(int y=0;y<3;y++) {
		for(int x=0;x<3;x++) {
			vec2 tap = vec2(float(x)-1.,float(y)-1.)/3.;
			color += texture(TEXTURE, UV+tap*span).rgb;
		}
	}
	COLOR=vec4(color/9.,1.);
}
