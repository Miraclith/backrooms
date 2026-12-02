#version 330 core
in vec3 p;
in vec3 n;
flat in int kind;
uniform bool mapMode;
uniform vec3 eye;
uniform vec3 lamps[24];
uniform int count;
uniform float time;
out vec4 color;
float hash(vec2 v){return fract(sin(dot(v,vec2(127.1,311.7)))*43758.5453);}
float noise(vec2 v){
    vec2 i=floor(v), f=fract(v);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),
               mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}
void main(){
    if(mapMode){
        color=vec4(kind==5 ? vec3(.98,.68,.28) : kind==6 ? vec3(.075,.07,.055) : vec3(.40,.39,.29),1);
        return;
    }
    vec3 N=normalize(n);
    vec2 uv=p.xz;
    float distanceToEye=length(eye-p);
    float floorHeight=-.16*clamp(p.x-4.,0.,8.);
    float lowFog=1.-smoothstep(.05,1.45,p.y-floorHeight);
    float fog=1.-exp(-max(distanceToEye-1.1,0.)*(.092+.049*lowFog));
    vec3 fogColor=vec3(.32,.30,.211);
    vec3 base;
    if(kind==0){
        uv=vec2(abs(N.x)>.5?p.z:p.x,p.y);
        float stripe=.5+.5*cos(uv.x*32.);
        float stains=noise(uv*.72)*noise(uv*2.3);
        base=mix(vec3(.61,.52,.24),vec3(.85,.75,.44),.34+.24*stripe-.48*stains);
        base*=.89+.20*hash(floor(uv*220.));
    }else if(kind==1){
        base=vec3(.35,.28,.18)*(.65+.28*noise(uv*2.)+.43*hash(floor(uv*210.)));
    }else if(kind==7){
        base=vec3(.063,.059,.055)*(.82+.18*noise(p.xz*12.));
    }else if(kind==2){
        vec2 joint=abs(fract(uv/.83)-.5);
        base=vec3(.60,.57,.47)*((max(joint.x,joint.y)>.48)? .45 : .9+.13*hash(floor(uv*125.)));
    }else{
        float edge=1.-smoothstep(.26,.50,abs(fract((p.z+p.x)*1.7)-.5));
        vec3 glow=mix(vec3(.66,.59,.33),vec3(1.,.96,.73),.63+.32*edge);
        color=vec4(pow(mix(glow,fogColor,fog),vec3(.83)),1);
        return;
    }
    vec3 light=vec3(.122,.111,.081);
    for(int i=0;i<count;i++){
        vec3 d=lamps[i]-p;
        float r=length(d);
        float pulse=1.+.10*sin(time*.72+float(i)*2.7);
        light+=vec3(1.,.94,.68)*pulse*max(dot(N,d/max(r,.01)),0.)*2.8/(1.+1.05*r*r);
    }
    vec3 shaded=base*light;
    color=vec4(pow(mix(shaded,fogColor,fog),vec3(.83)),1);
}



