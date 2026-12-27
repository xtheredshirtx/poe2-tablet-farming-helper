#version 440
// Wet flagstone floor with one light beam per drop.
// dN = x, beam height, z, selected. kN = beam colour.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float clock;
    float sc;
    float oy;
    vec2 size;
    vec4 d0; vec4 d1; vec4 d2; vec4 d3; vec4 d4; vec4 d5; vec4 d6; vec4 d7; vec4 d8;
    vec4 k0; vec4 k1; vec4 k2; vec4 k3; vec4 k4; vec4 k5; vec4 k6; vec4 k7; vec4 k8;
};
#define R size
#define T clock
vec2 FC() { return vec2(qt_TexCoord0.x, 1.0 - qt_TexCoord0.y) * R; }
vec3 P[9];
vec3 C[9];
float S[9];
void readDrops() {
    vec4 d[9] = vec4[9](d0, d1, d2, d3, d4, d5, d6, d7, d8);
    vec4 k[9] = vec4[9](k0, k1, k2, k3, k4, k5, k6, k7, k8);
    for (int i = 0; i < 9; i++) { P[i] = d[i].xyz; S[i] = d[i].w; C[i] = k[i].rgb; }
}
float h2(vec2 p){p=fract(p*vec2(123.34,456.21));p+=dot(p,p+45.32);return fract(p.x*p.y);}
float ns(vec2 x){vec2 i=floor(x),f=fract(x);f=f*f*(3.-2.*f);return mix(mix(h2(i),h2(i+vec2(1,0)),f.x),mix(h2(i+vec2(0,1)),h2(i+vec2(1,1)),f.x),f.y);}
float fb(vec2 p){float a=.5,s=0.;for(int i=0;i<5;i++){s+=a*ns(p);p=mat2(1.6,1.2,-1.2,1.6)*p+3.1;a*=.5;}return s;}
vec3 tile(vec2 p){p+=(vec2(ns(p*1.7),ns(p*1.7+9.))-.5)*.13;float row=floor(p.y/.62);p.x+=h2(vec2(row,2.))*1.3;float w=.78+.5*h2(vec2(row,5.));float col=floor(p.x/w);vec2 q=vec2(fract(p.x/w)*w,fract(p.y/.62)*.62);float d=min(min(q.x,w-q.x),min(q.y,.62-q.y));return vec3(d,h2(vec2(col,row)),h2(vec2(col+7.,row)));}
float ht(vec2 p){vec3 t=tile(p);float e=smoothstep(.0,.05,t.x+(ns(p*11.)-.5)*.024);return e*.055+(t.y-.5)*.03+(fb(p*3.6)-.5)*.055*e+(ns(p*34.)-.5)*.007+(ns(p*13.)-.5)*.012;}
void main(){readDrops();vec2 u=(FC()-.5*R)/R.y;u.y-=oy;u/=sc;
vec3 o=vec3(0.,3.5,5.1),f=normalize(vec3(0.,.12,-.35)-o),r=normalize(cross(f,vec3(0,1,0))),up=cross(r,f),d=normalize(f*1.62+r*u.x+up*u.y);
vec3 c=vec3(.0035,.0035,.004);float t=-o.y/d.y;
if(d.y<0.&&t<26.){vec3 p=o+d*t;vec2 q=p.xz;float e=.007+t*.0012;float a=ht(q);vec3 n=normalize(vec3(a-ht(q+vec2(e,0.)),e*.9,a-ht(q+vec2(0.,e))));
vec3 ti=tile(q);float jo=smoothstep(.0,.045,ti.x+(ns(q*11.)-.5)*.024);float st=fb(q*2.3+ti.z*9.);
vec3 al=mix(vec3(.03,.029,.029),vec3(.105,.099,.092),smoothstep(.25,.8,st))*(.65+.6*ti.y)*mix(.22,1.,jo);
float wet=smoothstep(.5,.66,fb(q*.75+4.));float rg=mix(.5,.17,wet);al*=1.-.4*wet;n=normalize(mix(n,vec3(0,1,0),wet*.55));
vec3 v=-d,k=normalize(vec3(-.55,.62,-.5));vec3 L=al*(.02+max(dot(n,k),0.)*vec3(.5,.54,.62)*1.25);
vec3 hh=normalize(k+v);L+=pow(max(dot(n,hh),0.),mix(14.,90.,wet))*vec3(.4,.45,.55)*mix(.025,.2,wet);
for(int i=0;i<9;i++){vec3 lp=vec3(P[i].x,.42,P[i].z)-p;float dd=dot(lp,lp);vec3 l=lp/sqrt(dd);float at=1./(1.+dd*6.5);
float nh=max(dot(n,normalize(l+v)),0.),aa=rg*rg,q2=nh*nh*(aa*aa-1.)+1.;float sp=aa*aa/(3.14*q2*q2)*.05;
L+=C[i]*(al*max(dot(n,l),0.)*2.3+min(sp,.45)*max(l.y,0.)*.8)*at*P[i].y;
float rr=length(q-P[i].xz);L+=C[i]*exp(-rr*11.)*.2*P[i].y;
L+=mix(C[i],vec3(1.),.55)*S[i]*(1.-smoothstep(.008,.02,abs(rr-.42)))*.55;}
c=mix(c,L,exp(-max(t-5.5,0.)*.27));}
for(int i=0;i<9;i++){vec2 w=P[i].xz-o.xz;float tt=dot(w,d.xz)/dot(d.xz,d.xz);vec2 z=o.xz+d.xz*tt;float ds=length(z-P[i].xz),y=o.y+d.y*tt;
if(y>-.05){float H=P[i].y,fl=.82+.18*ns(vec2(y*2.6-T*.7,float(i)*7.));float fade=exp(-max(y,0.)/(.12+.5*H))*smoothstep(-.05,.06,y);
c+=(C[i]*(exp(-ds*20.)*.42+exp(-ds*6.)*.03)+mix(C[i],vec3(1.),.7)*exp(-ds*80.)*.7)*fade*fl*min(H,1.1);}}
c*=1.-.5*smoothstep(.32,.92,abs(FC().x/R.x-.5)*1.75);
c=c*(2.51*c+.03)/(c*(2.43*c+.59)+.14);c=pow(c,vec3(.4545));c+=(h2(FC()+.5)-.5)/150.;fragColor=vec4(c,1.)*qt_Opacity;}
