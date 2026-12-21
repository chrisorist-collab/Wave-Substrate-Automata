shader_type canvas_item;
render_mode unshaded;
uniform sampler2D records : filter_nearest, repeat_disable;
uniform int count;
uniform int cell_count;
uniform bool shared_origin;
uniform int detector;
uniform mat3 frame;
uniform vec3 eye;
const float L = 0.42;
const float PITCH = 0.000009375;

vec4 row(int i, int j) { return texelFetch(records,ivec2(j,i),0); }

// Integrate only the dimensionless metric delay over the source-to-pixel path.
// Clip to each compressed 3D support before midpoint quadrature.
float delay(vec3 source, vec3 ray, float distance_to_pixel) {
	float offset = 0.0;
	for(int i=0; i<cell_count; i++){
		vec4 cell = row(i,0);
		vec3 d = cell.xyz-source;
		if(dot(d,d)==0.0) continue;
		float z = dot(d,ray);
		vec3 b = d-z*ray;
		float h2 = cell.w*cell.w-dot(b,b);
		if(h2<=0.0) continue;
		float half_span = sqrt(h2);
		float lo = max(0.0,z-half_span);
		float hi = min(distance_to_pixel,z+half_span);
		if(hi<=lo) continue;
		float ds = (hi-lo)/12.0;
		float peak = row(i,3).z;
		for(int k=0;k<12;k++){
			vec3 x = (ray*(lo+(float(k)+0.5)*ds)-d)/cell.w;
			float u = max(0.0,1.0-dot(x,x));
			float f = peak*u*u*u;
			offset += 0.25*ds*f/(1.30+abs(f));
		}
	}
	return offset;
}

vec3 srgb(vec3 x){
	return mix(12.92*x,1.055*pow(x,vec3(1.0/2.4))-.055,step(vec3(.0031308),x));
}

// Compute the physical pixel geometry only once per fragment when all
// incident packets share an emission point, including the metric path.
void geometry(vec3 source, vec3 delta, out vec3 local, out float r,
		out float shift, out float footprint) {
	vec3 d = eye-source;
	local = d+delta;
	r = length(local);
	vec3 n = local/max(r,1.e-25);
	float dr = (2.*dot(d,delta)+dot(delta,delta))/max(r+length(d),1.e-25);
	shift = dr;
	if(cell_count>0) shift+=delay(source,n,r);
	footprint = PITCH*length(vec2(dot(n,frame[0]),dot(n,frame[1])));
}

void fragment(){
	// The UV here addresses a physical pixel, never a view ray.
	vec2 pixel = floor(UV*vec2(3840.,2160.))+0.5;
	vec2 xy = (pixel-vec2(1920.,1080.))*vec2(PITCH,-PITCH);
	vec3 delta = frame*vec3(xy,0.);
	vec3 signal = vec3(0.);
	float field = 0.0;
	float averaged = 0.0;
	vec3 local=vec3(0.);
	float r=0.,shift=0.,footprint=0.;
	if(shared_origin && count>cell_count){
		geometry(row(cell_count,0).xyz,delta,local,r,shift,footprint);
	}
	for(int i=cell_count;i<count;i++){
		vec4 src = row(i,0); // origin, pulse half-width
		vec4 axis = row(i,1); // direction, physical wavelength
		vec4 spec = row(i,2); // linear tristimulus response, amplitude
		vec4 info = row(i,3); // centre phase, end-of-group, metric recoil, centre lag
		if(!shared_origin) {
			geometry(src.xyz,delta,local,r,shift,footprint);
		}
		float u = (info.w+shift)/src.w;
		if(abs(u)<1.0){
			float v = 1.0-u*u;
			// A snap-back is isotropic. Its launch point is a metric
			// source, not a glowing object or its own foreground lens.
			float back = info.z>0.5 ? 0.0 : r-dot(axis.xyz,local);
			float gain = L*inversesqrt(L*L+r*r+3.0*back*back);
			float amplitude = spec.a*gain*v*v*v*exp(-4.5*u*u);
			// A footprint beyond Nyquist measures mean-square power.
			float cycles = footprint/axis.w;
			if(cycles>0.5 || abs(shift)>65536.0*axis.w){
				averaged += 0.5*amplitude*amplitude;
			} else {
				float phase = info.x+shift/axis.w;
				field += amplitude*cos(TAU*fract(phase));
			}
		}
		// Equal-frequency fields interfere before intensity detection.
		if(info.y>0.5){
			float power = field*field+averaged;
			vec3 color = spec.rgb;
			if(detector==6) color=mix(color,vec3(1.,.87,.43),smoothstep(.002,.04,power));
			signal+=color*power;
			field=0.0;
			averaged=0.0;
		}
	}
	signal=max(vec3(0.),signal);
	if(detector==0) signal=log(vec3(1.)+signal*3.);
	COLOR=vec4(srgb(vec3(1.)-exp(-70.0*signal)),1.);
}
