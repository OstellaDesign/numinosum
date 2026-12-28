#pragma once

// Positions in the lab stay in world units. Both rendering paths use the
// same eye, vertical field of view, view-aligned section plane and cube.
namespace sculpture {
constexpr auto screen = R"GLSL(#version 330 core
out vec2 uv;
void main() {
    uv = vec2((gl_VertexID<<1)&2,gl_VertexID&2);
    gl_Position = vec4(uv*2.-1.,0.,1.);
}
)GLSL";

constexpr auto vertex = R"GLSL(#version 330 core
layout(location=0) in vec3 p;
layout(location=1) in vec3 tint;
uniform vec3 center, eye, rightDir, upDir, front;
uniform float radius, cut, grain, aspect, lens;
uniform float seconds,life,gravity,wind,friction,turbulence,pull,trail,streams,count;
uniform float sampleStep;
uniform int emission,palette;
uniform vec3 low,high,cuts;
out vec3 color;
out float fade;
void main() {
    vec3 x=(p-center)/radius;
    float id=float(gl_VertexID)*sampleStep;
    float h=fract(sin(mod(id,65521.)*3.71)*17831.4);
    float a=fract(id/count*streams);
    float t=fract(seconds/life-h-trail);
    float fadeAge=1.;
    if(emission>0){
        if(emission==2) fadeAge=step(a,fract(seconds/life));
        else {
            if(emission==3)t=.5-.5*cos(6.2831853*(seconds/life-trail));
            float age=t*life;
            float travel=age/(1.+friction*age);
            vec3 dir=vec3(cos(h*127.+a),sin(h*111.),cos(h*59.));
            float angle=floor(id/count*streams)*6.283185/streams;
            vec3 force=vec3(wind*cos(angle),-gravity,wind*sin(angle))-pull*x;
            x+=travel*(.5*age*force+turbulence*(dir+sin(5.*x.yzx+age*1.6)));
            if(emission==1)fadeAge=1.-smoothstep(.45,1.,t);
        }
    }
    vec3 v=x-eye;
    float z=dot(v,front);
    gl_Position=vec4(dot(v,rightDir)/aspect/lens,dot(v,upDir)/lens,0.,z);
    if(any(lessThan(x,cuts)) || dot(x,front)<cut || z<.008) gl_Position=vec4(2.,2.,0.,1.);
    color=palette==1?mix(low,high,clamp(dot(tint,vec3(.33)),0.,1.)):tint;
    gl_PointSize=clamp(grain*sqrt(3./max(.16,z)),1.1,60.);
    fade=fadeAge*exp(-trail*10.)*smoothstep(.012,.25,z)*min(1.,3.2/z);
}
)GLSL";

constexpr auto particle = R"GLSL(#version 330 core
in vec3 color;
in float fade;
out vec4 result;
void main() {
    vec2 p=gl_PointCoord*2.-1.;
    float w=max(0.,1.-dot(p,p));
    result=vec4(color,1.)*w*w*fade;
}
)GLSL";

constexpr auto fragment = R"GLSL(#version 330 core
in vec2 uv;
out vec4 result;
uniform sampler3D volume;
uniform sampler2D sparks;
uniform int material,palette;
uniform vec3 low,high,cuts;
uniform float rough,kicker,scatter;
float hit=0.;
uniform float aspect, lens, cut, threshold, exposure, lightAngle, cell, gain;
uniform vec3 eye, rightDir, upDir, front;
float field(vec3 p) {return textureLod(volume,p*.5+.5,0.).r;}
vec3 normalAt(vec3 p) {
    vec3 d=vec3(cell*.86,0.,0.);
    return normalize(vec3(field(p-d.xyy)-field(p+d.xyy),
                          field(p-d.yxy)-field(p+d.yxy),
                          field(p-d.yyx)-field(p+d.yyx))+vec3(1.e-7));
}
float occlusion(vec3 p,vec3 dir) {
    float v=0.,w=.35;
    for(int i=0;i<7;++i){
        float t=float(i+1);
        v+=w*smoothstep(.12,1.,field(p+dir*cell*(1.+t*t*.61)));
        w*=.83;
    }
    return exp(-1.75*v);
}
vec3 surface(vec3 p,vec3 rd,float depth,bool cap) {
    vec3 n=cap ? -front : normalAt(p);
    n=faceforward(n,rd,n);
    vec3 l=normalize(cos(lightAngle)*rightDir+sin(lightAngle)*upDir-front*.72);
    float ao=occlusion(p,n),shadow=occlusion(p,l);
    // Give the interior a small amount of camera fill on inward-facing walls.
    if(field(p+n*cell*.75)>threshold) {
        ao=max(.6,ao);
        shadow=max(.43,shadow);
    }
    float diffuse=max(dot(l,n),0.)*shadow;
    vec3 r=reflect(rd,n);
    float rim=pow(1.-max(0.,dot(n,-rd)),3.);
    float strip=dot(r,normalize(-rightDir+upDir*.76-front*.18));
    float softbox=pow(max(0.,strip),9.)*1.9+pow(max(0.,dot(r,l)),64.)*3.3;
    float edge=pow(max(0.,dot(r,normalize(rightDir*.9+front+upDir*.3))),7.);
    float band=exp(-abs(dot(r,upDir)+.32)*21.)*.72;
    float fill=.5+.5*dot(n,upDir);
    vec3 c;
    if(material==1){
        // Tinted gold with two reflected studio strips and a cool kicker.
        vec3 metal=vec3(1.,.49,.119);
        c=metal*(.045+.55*diffuse+.14*fill*fill)*ao;
        c+=vec3(1.,.73,.32)*(softbox*shadow+band*ao+.52*rim*ao);
        c+=vec3(.64,.78,1.)*edge*ao;
        c+=vec3(1.,.87,.63)*pow(max(0.,dot(l,r)),170.)*shadow*2.;
    } else if(material==2){
        // Two-sided glass impression. Optical thickness comes from the field.
        float thickness=0.;
        for(int i=1;i<=26;++i) thickness+=min(1.,field(p+rd*cell*float(i)*2.))*.064;
        vec3 frost=mix(vec3(.055,.18,.34),vec3(.06,.68,.68),min(1.,thickness));
        c=frost*(.35+diffuse+fill*.32)*ao+vec3(.28,.78,1.)*(rim*1.8+band*.65+edge)*ao;
        c+=vec3(.87,.92,1.)*softbox*.78*shadow+vec3(.28,.07,.38)*(1.-fill);
    } else if(material==3){
        c=vec3(.54,.53,.59)*(.027+.85*diffuse+.20*fill)*ao;
        c+=vec3(.66,.69,.74)*(.1*softbox*shadow+(.55*edge+rim*.18)*ao);
    } else {
        c=vec3(.91,.74,.55)*(.1+.85*diffuse+.29*fill)*ao;
        c+=vec3(.91,.86,.74)*(.22*softbox+edge+.32*rim)*ao;
    }
    if(material>=6){
        vec3 dye=material==6?vec3(.042,.55,.34):material==7?vec3(.9,.26,.095):vec3(.85,.81,.75);
        float vein=sin(dot(p,vec3(11.,22.,18.))+3.*sin(p.z*9.+sin(p.x*20.))+sin(34.*p.y));
        if(material==8)dye*=.32+.68*smoothstep(-1.,-.58,vein);
        if(palette==1)dye=mix(low,high,.5+.5*vein);
        vec3 halfway=normalize(l-rd);
        float nl=max(.001,dot(n,l)),nv=max(.001,dot(n,-rd)),nh=max(.001,dot(n,halfway));
        float a2=pow(rough,4.),g=(rough+1.)*(rough+1.)/8.;
        float D=a2/(3.14159*pow(nh*nh*(a2-1.)+1.,2.));
        float G=nl*nv/((nl*(1.-g)+g)*(nv*(1.-g)+g));
        float F=.04+.96*pow(1.-max(0.,dot(halfway,l)),5.);
        float depthSum=0.;
        for(int j=1;j<12;++j)depthSum+=min(1.,field(p-n*cell*float(j)));
        c=dye*(.09+.8*diffuse+.22*fill)*ao;
        c+=dye*scatter*exp(-depthSum*.22)*(.6+rim*2.);
        c+=vec3(1.,.92,.85)*(D*F*G/(4.*nv)*shadow+.16*softbox+.28*band);
    }else if(palette==1) c=mix(low,high,clamp(.5+dot(n,upDir)*.5,0.,1.))*dot(c,vec3(.65));
    c+=vec3(.46,.68,1.)*kicker*ao*(.44*edge+.16*pow(max(0.,dot(n,normalize(rightDir+front))),2.));
    if(cap) {
        float f=field(p);
        float contour=pow(.5+.5*cos(26.*f),8.);
        c=mix(c,vec3(1.,.29,.055)*(.25+min(f,1.)*.55+contour*.42),.80);
    }
    return c*exp(-max(depth-2.7,0.)*.18);
}
vec3 trace(vec3 rd,vec3 bg) {
    vec3 inv=1./(rd+vec3(1.e-8));
    vec3 a=(max(vec3(-1.),cuts)-eye)*inv,b=(1.-eye)*inv;
    vec3 lo=min(a,b),hi=max(a,b);
    float tc=(cut-dot(eye,front))/dot(rd,front);
    float start=max(max(.008,tc),max(max(lo.x,lo.y),lo.z));
    float endT=min(hi.x,min(hi.y,hi.z));
    if(endT<=start) return bg;
    float t=start,stepSize=cell*.64;
    if(material==9 || material==10){
        vec3 sum=vec3(0.);float trans=1.;
        for(int j=0;j<360 && t<endT && trans>.012;++j,t+=cell*.83){
            vec3 p=eye+t*rd;
            float mass=field(p);
            if(mass<.005)continue;
            float alpha=1.-exp(-mass*cell*9./threshold);
            vec3 fire=mix(low,high,smoothstep(.0,1.3,mass));
            vec3 smoke=mix(vec3(.11,.14,.23),vec3(.98,.88,.75),exp(-field(p+upDir*cell*3.)));
            sum+=trans*alpha*(material==9?fire*(.35+mass):smoke);
            trans*=1.-alpha;
            if(hit==0. && trans<.8)hit=t;
        }
        return sum+bg*trans;
    }
    bool inside=field(eye+rd*t)>=threshold;
    if(inside && (tc==start || start>.009)){hit=t;return surface(eye+rd*t,rd,t,true);}
    for(int i=0;i<440 && t<endT;++i) {
        float prev=t;
        t+=stepSize;
        if((field(eye+rd*t)>=threshold)!=inside) {
            for(int j=0;j<5;++j) {
                float mid=(t+prev)*.5;
                if((field(eye+rd*mid)>=threshold)==inside) prev=mid; else t=mid;
            }
            vec3 p=eye+rd*t;
            hit=t;vec3 lit=surface(p,rd,t,false);
            if(material==2){
                // Transmission through the first surface to the next boundary.
                bool transmitted=false;
                for(int j=2;j<175;++j) {
                    float farT=t+float(j)*cell;
                    if(farT>endT) break;
                    vec3 q=eye+rd*farT;
                    if(!transmitted && field(q)<threshold) {
                        lit+=vec3(.08,.38,.5)*pow(1.-abs(dot(normalAt(q),rd)),2.);
                        transmitted=true;
                    } else if(transmitted && field(q)>=threshold) {
                        vec3 backNormal=normalAt(q);
                        lit+=vec3(.14,.48,.48)*(.22+.78*abs(dot(backNormal,upDir)));
                        break;
                    }
                }
                lit=mix(bg,lit,.7);
            }
            return lit;
        }
    }
    return bg;
}
void main() {
    vec2 v=uv*2.-1.;
    v.x*=aspect;
    vec3 rd=normalize(front+lens*(rightDir*v.x+upDir*v.y));
    vec3 bg=vec3(.0012,.0011,.0023)+vec3(.004,.003,.008)*exp(-dot(v,v)*1.45);
    vec3 c;
    if(material==0 || material==4){
        vec2 local=gl_FragCoord.xy/vec2(textureSize(sparks,0));
        vec4 dust=texture(sparks,local);
        float mass=dust.a;
        vec3 tint=dust.rgb/max(.00001,mass);
        if(material==0) {
            vec3 ice=mix(vec3(.05,.26,.77),vec3(1.,.72,.38),tint.r*tint.g);
            c=bg+mix(ice,tint,.25)*log(1.+mass*gain)*.6;
        } else {
            vec2 px=1./vec2(textureSize(sparks,0));
            vec3 glow=vec3(0.);
            for(int j=0;j<12;++j) {
                float a=2.4*float(j);
                glow+=min(vec3(5.),texture(sparks,local+px*(1.+float(j))*
                         vec2(cos(a),sin(a))).rgb*gain);
            }
            c=bg+tint*tint*log(1.+mass*gain)*1.4+glow*.018;
        }
    } else c=trace(rd,bg);
    vec3 mapped=1.-exp(-c*exposure);
    result=vec4(pow(max(mapped,vec3(0.)),vec3(.49)),min(1.,hit*.1));
}
)GLSL";
constexpr auto optics=R"GLSL(#version 330 core
in vec2 uv;
out vec4 result;
uniform sampler2D film;
uniform float bloom,aperture,focus,scale;
uniform vec2 marker;
void main(){
    vec2 px=1./vec2(textureSize(film,0)),u=gl_FragCoord.xy*px;
    vec4 base=texture(film,u);
    float blur=aperture*min(1.,abs(base.a*10.-focus))*scale;
    vec3 c=base.rgb,halo=vec3(0.);
    if(blur>.1 || bloom>.001){
        for(int i=0;i<16;++i){
            float a=2.4*float(i);
            vec2 v=px*vec2(cos(a),sin(a))*sqrt((float(i)+.5)/16.);
            if(blur>.1)c+=texture(film,u+v*blur).rgb;
            vec3 h=texture(film,u+v*scale*14.).rgb;
            halo+=max(vec3(0.),h-.5);
        }
        if(blur>.1)c/=17.;
        c+=halo*bloom*.16;
    }
    float d=distance(marker,gl_FragCoord.xy)/scale;
    if(abs(d-8.)<1.25 || d<1.5)c=vec3(1.,.92,.42);
    result=vec4(c,1.);
}
)GLSL";
}
