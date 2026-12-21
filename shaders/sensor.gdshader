shader_type canvas_item;
render_mode unshaded;
uniform sampler2D records : filter_nearest, repeat_disable;
uniform int count;
uniform int detector = 5;
uniform vec3 eye;
uniform mat3 frame;
uniform float exposure = 1.6;
uniform bool contours = true;

float noise21(vec2 uv) {
	vec3 p = fract(vec3(uv.xyx)*vec3(.1031,.1030,.0973));
	p += dot(p,p.yzx+33.33);
	return fract((p.x+p.y)*p.z);
}
float sq(float v){return v*v;}
vec4 row(int i, int j){return texelFetch(records,ivec2(j,i),0);}
vec3 srgb(vec3 x){
	return mix(x*12.92,1.055*pow(max(x,vec3(0.0)),vec3(1.0/2.4))-.055,step(vec3(.0031308),x));
}

void fragment(){
	vec2 film = (UV-0.5)*vec2(36.0,-20.25);
	vec3 ray = frame*normalize(vec3(film,-32.0));
	vec3 radiance=vec3(0.0);
	vec3 coherent=vec3(0.0);
	vec3 quadrature=vec3(0.0);
	float warp=0.0;
	// Pending signed deflection is applied only behind its source.
	// Front to back. Each tone has an analytic ray interval. No world steps.
	for(int i=0;i<count;i++){
		vec4 ball=row(i,0);
		vec4 data=row(i,1); // unit carrier axis, log10 wavelength
		vec4 spec=row(i,2); // linear response, centre amplitude
		vec4 info=row(i,3); // phase, sign, metric on first cell row, travel
		vec3 rel=ball.xyz-eye;
		float z=dot(ray,rel);
		float r=ball.w;
		vec3 b=(ray*z-rel)/r;
		float q=dot(b,b);
		if(z < -r) continue;
		if(info.y!=0.0){
			// Thin metric screen. All cells act before spectral selection.
			if(q<25.0 && z>0.0){
				float lens=info.z/(1.3+abs(info.z))*exp(-q*.32);
				warp+=lens;
				ray=normalize(ray-.028*lens*b);
				float dot_psf=exp(-q*4.5)+.32*exp(-sq((sqrt(q)-.82)*13.0));
				vec3 tint=info.y>0.0?vec3(.2,1.,.84):vec3(1.,.24,.48);
				if(contours) radiance+=tint*dot_psf*abs(info.z);
				radiance+=spec.rgb*sq(spec.a)*dot_psf;
			}
			continue;
		}
		if(q>=1.0) continue;
		float half_chord=sqrt(1.0-q);
		float t0=max(-half_chord,-z/r);
		float span=half_chord-t0;
		if(span<=0.0) continue;
		// Average the unresolved quadratic carrier over the footprint.
		float pitch=max(z,0.0)*.009375/32.0;
		float log_cycles=log(r)/log(10.0)-data.w;
		float cycles=pow(10.0,min(log_cycles,5.0));
		float axial=dot(ray,data.xyz);
		float resolved=1.0-smoothstep(.18,.48,cycles*max(abs(axial)*span/12.0,pitch/r));
		float phi=info.x+.065*warp;
		float column=0.0;
		float real_part=0.0;
		float gradient=0.0;
		for(int k=0;k<12;k++){
			float t=t0+span*(float(k)+.5)/12.0;
			float u=max(0.0,1.0-q-t*t);
			float env=u*u*u;
			float arg=TAU*(phi+cycles*(dot(b,data.xyz)+axial*t));
			float f=cos(arg);
			column+=env*env*mix(.5,f*f,resolved);
			real_part+=env*f*resolved;
			gradient+=u*u*f*resolved;
		}
		float weight=span/12.0;
		float power=column*weight*sq(spec.a);
		float rho=sqrt(q);
		// First-order optical metric from the signed, footprint-averaged field.
		float field=real_part*weight*spec.a;
		float bend=field/(1.3+abs(field));
		warp+=bend;
		ray=normalize(ray-.015*b*bend);
		if(all(equal(spec.rgb,vec3(0.0)))) continue;
		if(detector==7){
			// Common phase reference on the ray's plane nearest world zero.
			// I and Q preserve beating even for an unresolved carrier.
			vec3 reference=(-ray*dot(eye,ray)-rel)/r;
			float angle=TAU*(phi+cycles*dot(reference,data.xyz));
			vec3 magnitude=sqrt(spec.rgb*power*2.85);
			coherent+=magnitude*cos(angle);
			quadrature+=magnitude*sin(angle);
			power*=.25;
		}
		if(detector==8){
			power+=abs(gradient)*weight*rho*sq(spec.a);
		}
		vec3 color=spec.rgb;
		if(detector==6) color=mix(color,vec3(1.,.87,.43),smoothstep(.025,.3,power));
		radiance+=color*power*3.8;
		// Instrument overlay: compressed phase contours, never fed back to physics.
		if(contours || detector==1 || detector==0 || detector==7){
			float turns=3.0+log2(1.0+max(log_cycles,0.0));
			float front=turns*(rho*.91+dot(b,data.xyz)*.32)-info.w*1.45+phi;
			if(detector==1) front+=.34*sin(dot(b,vec3(29.,63.,81.))+warp);
			float ring=pow(.5+.5*cos(TAU*front),38.);
			float fine=pow(.5+.5*cos(TAU*(front*3.0+rho*.3)),18.);
			float rim=exp(-sq((rho-.88)*31.));
			float inner=exp(-sq((rho-.68)*7.));
			float envelope=pow(max(0.,1.-q),.65);
			float lines=(.48*ring+.033*fine+.082*inner+.27*rim)*envelope;
			radiance+=color*sq(spec.a)*lines;
		}

	}
	radiance+=coherent*coherent+quadrature*quadrature;
	vec3 signal=max(radiance,vec3(0.0));
	if(detector==0) signal=log(vec3(1.)+signal*3.0);
	vec3 mapped=srgb(vec3(1.0)-exp(-exposure*signal));
	vec2 p=film/20.25;
	vec3 floor_color=vec3(.017,.032,.059)+vec3(.015,.032,.046)*exp(-dot(p,p)*3.5);
	float grain=noise21(FRAGCOORD.xy);
	floor_color+=.009*(grain-.5);
	COLOR=vec4(floor_color+(1.0-floor_color)*mapped,1.);
}
