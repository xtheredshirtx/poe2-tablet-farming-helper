#version 440
// Ray-marched carved stone.
// A and B are glyph numbers, M moves from one to the other. `lit` counts glowing sockets.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float glyphFrom;
    float glyphTo;
    float blend;
    vec2 size;
    vec2 rot;
    vec3 glowColor;
    float clock;
    float off;
    float sc;
    float lit;
    float up;
};
// Built five times: a tablet, WAYSTONE, MASTER (a Waystone with four sockets),
// REMNANT (a standing stone with five runes) and ICON (a brighter tablet on nothing,
// where `lit` makes the carving thicker).
#ifdef MASTER
#define WAYSTONE 1
#define SOCKETS 4.
#else
#define SOCKETS 8.
#endif
#if defined(WAYSTONE) || defined(REMNANT)
#define MIRROR .16  // figures are read over the floor
#else
#define MIRROR .5
#endif
#define A glyphFrom
#define B glyphTo
#define M blend
#define R size
#define gc glowColor
#define T clock
vec2 FC() { return vec2(qt_TexCoord0.x, 1.0 - qt_TexCoord0.y) * R; }
float h3(vec3 p){p=fract(p*.3183099+.1);p*=17.;return fract(p.x*p.y*p.z*(p.x+p.y+p.z));}
float ns(vec3 x){vec3 i=floor(x),f=fract(x);f=f*f*(3.-2.*f);
return mix(mix(mix(h3(i),h3(i+vec3(1,0,0)),f.x),mix(h3(i+vec3(0,1,0)),h3(i+vec3(1,1,0)),f.x),f.y),mix(mix(h3(i+vec3(0,0,1)),h3(i+vec3(1,0,1)),f.x),mix(h3(i+vec3(0,1,1)),h3(i+vec3(1,1,1)),f.x),f.y),f.z);}
float fb(vec3 p){float a=.5,s=0.;for(int i=0;i<5;i++){s+=a*ns(p);p=p*2.03+7.1;a*=.5;}return s;}
float seg(vec2 p,vec2 a,vec2 b){vec2 q=p-a,d=b-a;return length(q-d*clamp(dot(q,d)/dot(d,d),0.,1.));}
float ves(vec2 p,float r,float d){p=abs(p);float b=sqrt(r*r-d*d);return ((p.y-b)*d>p.x*b)?length(p-vec2(0.,b)):length(p-vec2(-d,0.))-r;}
#ifdef WAYSTONE
// The sockets round the rim are folded into one so the shader stays quick to compile.
vec3 so(vec2 p){const float n=6.2831853/SOCKETS;float a=1.57079633-atan(p.y,p.x)+n*.5;a=mod(a,6.2831853);float i=floor(a/n),t=a-i*n-n*.5;return vec3(length(p)*vec2(cos(t),sin(t))-vec2(.63,0.),i);}
#ifdef MASTER
float gl(vec2 p,float k){float r=length(p);vec2 q=vec2(abs(p.x),p.y);
if(k<.5){float n=.78539816,t=mod(atan(p.y,p.x)+n*.5,n)-n*.5;vec2 v=r*vec2(cos(t),sin(t));float d=min(abs(r-.1),abs(r-.22));d=min(d,seg(v,vec2(.22,.05),vec2(.31,.035)));d=min(d,seg(v,vec2(.22,-.05),vec2(.31,-.035)));return min(d,seg(v,vec2(.31,-.035),vec2(.31,.035)));}
if(k<1.5){float d=seg(q,vec2(0.,-.32),vec2(0.,-.1));d=min(d,seg(q,vec2(0.,-.1),vec2(.16,.03)));d=min(d,seg(q,vec2(.16,.03),vec2(.2,.32)));d=min(d,seg(q,vec2(.16,.03),vec2(.32,.12)));d=min(d,seg(q,vec2(.18,.16),vec2(.07,.27)));return min(d,seg(q,vec2(0.,-.24),vec2(.1,-.17)));}
float d=abs(ves(p.yx,.42,.24));d=min(d,abs(abs(p.x)+abs(p.y)-.1)*.7071);d=min(d,seg(q,vec2(0.,.23),vec2(0.,.35)));d=min(d,seg(q,vec2(.12,.2),vec2(.18,.31)));return min(d,seg(q,vec2(0.,-.23),vec2(0.,-.35)));}
#else
float gl(vec2 p,float k){float r=length(p);vec2 q=abs(p);if(q.y>q.x)q=q.yx;float d=abs(q.x*.32+q.y-.1)*.95;d=max(d,q.x-.33);d=min(d,abs(r-.045));vec2 e=abs(vec2(p.x+p.y,p.x-p.y))*.7071;if(e.y>e.x)e=e.yx;d=min(d,seg(e,vec2(.15,0.),vec2(.23,0.)));return d;}
#endif
float gr(vec2 p){vec3 s=so(p);float w=clamp(lit-s.z,0.,1.);float g=w>0.?max(length(s.xy)-.034,0.)+.03*(1.-w):9.;return min(gl(p,M<.5?A:B)+.03*(1.-abs(2.*M-1.)),g);}
float ed(vec2 p){return length(p)-.83;}
float fr(vec2 p){float r=length(p),d=min(abs(r-.775),min(abs(r-.755),abs(r-.49)));d=min(d,abs(length(so(p).xy)-.068));float n=6.2831853/64.,t=mod(atan(p.y,p.x)+n*.5,n)-n*.5;vec2 v=r*vec2(cos(t),sin(t));return min(d,seg(v,vec2(.462,0.),vec2(.482,0.)));}
#elif defined(REMNANT)
// Five rune slots, lit from the bottom up.
float ed(vec2 p){float w=mix(.41,.27,(p.y+.95)/1.9);return max(max(abs(p.x)-w,-p.y-.95),(p.y-.98+abs(p.x)*.7)*.82);}
vec3 sl(vec2 p){float i=clamp(floor((p.y+.77)/.3),0.,4.);return vec3(p.x,p.y+.62-i*.3,i);}
float gr(vec2 p){vec3 s=sl(p);float w=clamp(lit-s.z,0.,1.);if(w<=0.)return 9.;vec2 q=s.xy;if(mod(s.z,2.)>.5)q.y=-q.y;float a=h3(vec3(s.z,4.,1.)),b=h3(vec3(s.z,7.,2.)),u=a>.5?1.:-1.,v=b>.4?1.:-1.;
float d=seg(q,vec2(0.,-.075),vec2(0.,.075));d=min(d,seg(q,vec2(0.,.075-.03*b),vec2(u*.055,.02+.02*a)));d=min(d,seg(q,vec2(0.,-.03+.03*a),vec2(v*.055,-.06+.05*b)));return d+.03*(1.-w);}
float fr(vec2 p){float e=ed(p),d=min(abs(e+.05),abs(e+.068));vec3 s=sl(p);return min(d,min(abs(length(s.xy)-.112),abs(length(s.xy)-.128)));}
#else
float gl(vec2 p,float k){float r=length(p),a=atan(p.y,p.x);
if(k<.5){float n=6.2831853/12.,t=mod(a+n*.5,n)-n*.5;vec2 q=r*vec2(cos(t),sin(t));float odd=mod(floor((a+n*.5)/n),2.);return min(abs(r-.17),min(abs(r-.075),seg(q,vec2(.225,0.),vec2(mix(.36,.29,odd),0.))));}
if(k<1.5){float d=abs(r-.34);vec2 u=vec2(-.294,.17),v=vec2(.294,.17),w=vec2(0.,-.34);d=min(d,min(seg(p,u,v),min(seg(p,v,w),seg(p,w,u))));return min(d,min(abs(r-.1),seg(p,vec2(0.,.17),vec2(0.,.34))));}
if(k<2.5){vec2 q=abs(p);float d=abs((q.x*1.25+q.y*.8)-.3)*.68;d=min(d,abs((q.x*1.25+q.y*.8)-.18)*.68);d=min(d,seg(p,vec2(0.,-.43),vec2(0.,.1)));return min(d,seg(q,vec2(.24,0.),vec2(.33,0.)));}
if(k<3.5){float d=abs(ves(p,.46,.27));d=min(d,abs(ves(p,.34,.27)));vec2 q=vec2(abs(p.x),p.y);d=min(d,seg(q,vec2(.2,.14),vec2(.3,.24)));d=min(d,seg(q,vec2(.23,0.),vec2(.34,0.)));return min(d,seg(q,vec2(.2,-.14),vec2(.3,-.24)));}
if(k<4.5){float d=abs(r-.33);d=max(d,.05-abs(p.x*.8+p.y*.6));d=min(d,seg(p,vec2(-.2,.27),vec2(.03,-.02)));d=min(d,seg(p,vec2(.03,-.02),vec2(.22,.25)));d=min(d,seg(p,vec2(.03,-.02),vec2(-.06,-.33)));return min(d,seg(p,vec2(-.02,-.17),vec2(.24,-.23)));}
if(k>6.5){vec2 q=vec2(abs(p.x),p.y);float d=seg(q,vec2(0.,-.3),vec2(.31,-.3));d=min(d,seg(q,vec2(.25,-.3),vec2(.25,-.17)));d=min(d,seg(q,vec2(.25,-.17),vec2(.17,-.17)));d=min(d,seg(q,vec2(.17,-.17),vec2(.17,-.04)));d=min(d,seg(q,vec2(.17,-.04),vec2(.09,-.04)));d=min(d,seg(q,vec2(.09,-.04),vec2(.09,.07)));d=min(d,seg(q,vec2(0.,.07),vec2(.09,.07)));vec2 s=vec2(q.x,p.y-.22);d=min(d,abs(length(s)-.065));d=min(d,seg(s,vec2(.11,0.),vec2(.17,0.)));d=min(d,seg(s,vec2(.08,.08),vec2(.12,.12)));return min(d,seg(s,vec2(0.,.11),vec2(0.,.16)));}
if(k>5.5){vec2 q=vec2(abs(p.x),p.y);float d=seg(q,vec2(0.,-.36),vec2(0.,.36));d=min(d,seg(q,vec2(0.,.17),vec2(.2,.32)));d=min(d,seg(q,vec2(0.,-.03),vec2(.2,.12)));d=min(d,seg(q,vec2(.2,.12),vec2(.2,.32)));d=min(d,seg(q,vec2(0.,-.24),vec2(.15,-.13)));return min(d,seg(q,vec2(.15,-.13),vec2(.27,-.22)));}
float d=abs(ves(p.yx,.5,.34));d=min(d,min(abs(r-.1),max(r-.03,0.)));vec2 q=vec2(abs(p.x),p.y);d=min(d,seg(q,vec2(0.,.22),vec2(0.,.36)));d=min(d,seg(q,vec2(.13,.2),vec2(.19,.32)));return min(d,seg(q,vec2(0.,-.22),vec2(0.,-.36)));}
// The old glyph closes up, then the new one opens.
#ifdef ICON
float gr(vec2 p){float r=length(p),n=6.2831853/8.,t=mod(atan(p.y,p.x)+n*.5,n)-n*.5;vec2 v=r*vec2(cos(t),sin(t));return min(abs(r-.2),seg(v,vec2(.33,0.),vec2(.45,0.)))-lit;}
#else
float gr(vec2 p){return gl(p,M<.5?A:B)+.03*(1.-abs(2.*M-1.));}
#endif
float oct(vec2 p,vec2 b,float c){p=abs(p)-b;return max(max(p.x,p.y),(p.x+p.y+c)*.7071);}
float ed(vec2 p){return oct(p,vec2(.62,.86),.2);}
float fr(vec2 p){float d=min(abs(oct(p,vec2(.545,.765),.17)),abs(oct(p,vec2(.52,.74),.165)));float r=length(p);d=min(d,min(abs(r-.425),abs(r-.475)));float n=6.2831853/48.,t=mod(atan(p.y,p.x)+n*.5,n)-n*.5;vec2 v=r*vec2(cos(t),sin(t));d=min(d,seg(v,vec2(.437,0.),vec2(.463,0.)));vec2 q=vec2(p.x,abs(p.y)-.625);float c=floor(q.x/.068+.5);if(abs(c)<4.5&&abs(q.y)<.06){vec2 u=vec2(q.x-c*.068,q.y);float s=h3(vec3(c,sign(p.y),3.));d=min(d,seg(u,vec2(0.,-.028),vec2(0.,.028)));if(s>.35)d=min(d,seg(u,vec2(0.,(s-.6)*.06),vec2(.02,(s-.4)*.07)));}return d;}
#endif
mat3 rm(){float a=rot.x,b=rot.y;return mat3(cos(a),0.,sin(a),0.,1.,0.,-sin(a),0.,cos(a))*mat3(1.,0.,0.,0.,cos(b),-sin(b),0.,sin(b),cos(b));}
float body(vec3 p){float o=ed(p.xy);vec2 w=vec2(o,abs(p.z)-.105)+.035;return min(max(w.x,w.y),0.)+length(max(w,0.))-.035;}
float mp(vec3 p){float d=body(p);if(d>.08)return d-.02;
float e=smoothstep(-.1,.0,ed(p.xy));
d+=(ns(p*7.)-.5)*.014*(.35+e)+(ns(p*23.)-.5)*.006+(smoothstep(.6,.82,ns(p*5.+3.))*.05+smoothstep(.55,.8,ns(p*13.))*.016)*e;
if(p.z>.03){float g=gr(p.xy);d+=.03*(1.-smoothstep(.005,.015,g))+.011*(1.-smoothstep(.005,.0105,fr(p.xy)));}
return d;}
// A loop, not four calls, because every call is copied into the compiled shader.
vec3 nm(vec3 p){vec3 n=vec3(0.);for(int i=0;i<4;i++){vec3 e=.0016*(2.*vec3(float(((i+3)>>1)&1),float((i>>1)&1),float(i&1))-1.);n+=e*mp(p+e);}return normalize(n);}
float tr(vec3 o,vec3 d,out float near){float b=dot(o,d),c=dot(o,o)-1.35,q=b*b-c;near=9.;if(q<0.)return -1.;q=sqrt(q);float t=max(-b-q,0.),m=-b+q;for(int i=0;i<90;i++){float s=mp(o+d*t);near=min(near,s);if(s<.0012)return t;t+=s*.72;if(t>m)break;}return -1.;}
float sh(vec3 p,vec3 l){float t=.03,r=1.;for(int i=0;i<18;i++){float s=body(p+l*t);r=min(r,9.*s/t);t+=clamp(s,.03,.2);if(r<.01||t>2.)break;}return clamp(r,0.,1.);}
vec3 shade(vec3 p,vec3 d,mat3 m){vec3 n=nm(p),v=-d;float st=fb(p*3.2),fine=ns(p*70.);
vec3 al=mix(vec3(.012,.012,.0135),vec3(.058,.054,.05),smoothstep(.28,.78,st))*(.75+.5*fine);
float vn=1.-smoothstep(.0,.03,abs(fb(p*2.1+4.)-.5));al+=vn*vec3(.026,.024,.021);
float mt=p.z>.03?(1.-smoothstep(.0045,.0075,fr(p.xy)))*smoothstep(.3,.5,ns(p*vec3(11.,11.,3.))+.18):0.;float rg=mix(.36+.3*st,.3+.2*fine,mt);al*=1.-.8*mt;vec3 F0=mix(vec3(.04),vec3(.86,.58,.3),mt);vec3 c=vec3(0.);
vec3 L[3];L[0]=normalize(vec3(-.95,.8,.42));L[1]=normalize(vec3(.95,.25,-.28));L[2]=normalize(vec3(-.9,-.1,-.35));
vec3 K[3];K[0]=vec3(3.9,3.55,3.1);K[1]=vec3(1.5,1.8,2.3);K[2]=vec3(.7,.62,.55);
for(int i=0;i<3;i++){vec3 l=L[i]*m;float nl=max(dot(n,l),0.);if(nl>0.){vec3 hv=normalize(l+v);float nh=max(dot(n,hv),0.),a=rg*rg,dd=nh*nh*(a*a-1.)+1.;vec3 sp=a*a/(3.1416*dd*dd)*(F0+(1.-F0)*pow(1.-max(dot(hv,v),0.),5.))*.9;float s=i==0?sh(p+n*.02,l):1.;c+=(al*.75+sp)*K[i]*nl*s;}}
c+=al*(.16+.12*n.y)+mt*vec3(.05,.031,.015)*(1.+n.y+n.x*-.6);
if(p.z>.03){float g=gr(p.xy),f=fr(p.xy);float w=.82+.18*ns(vec3(p.xy*5.,T*.35));c*=1.-.6*(1.-smoothstep(.0,.03,min(g,f+.004)))*(1.-mt);c+=gc*(pow(1.-smoothstep(.0,.0125,g),1.6)*2.3+exp(-g*34.)*.2+exp(-g*8.)*.03)*w;c+=gc*mt*.035*exp(-max(length(p.xy)-.3,0.)*5.);}
return c;}
#ifdef ICON
void main(){vec2 u=(FC()-.5*R)/R.y;u.x-=off;u.y-=.092+up;u/=sc;mat3 m=rm();vec3 o=vec3(0.,0.,4.4)*m,d=normalize(vec3(u*1.02,-2.05))*m;
float near,t=tr(o,d,near);if(t<=0.){fragColor=vec4(0.);return;}vec3 p=o+d*t;
vec3 c=shade(p,d,m)*2.4;float e=ed(p.xy);
if(p.z>.03)c+=vec3(.5,.27,.09)*smoothstep(.02,.0,abs(e+.03)-.012-lit*.6)*.55;
// Small sizes: dark face, strong sign.
if(p.z>.03&&lit>.01){float k=smoothstep(.01,.03,lit);c=mix(c*(1.-.8*k*step(.07,-e)),vec3(1.9,.85,.2),k*smoothstep(.012,-.004,gr(p.xy)));}
c=c*(2.51*c+.03)/(c*(2.43*c+.59)+.14);fragColor=vec4(pow(c,vec3(.4545)),1.)*qt_Opacity;}
#else
void main(){vec2 u=(FC()-.5*R)/R.y;u.x-=off;u.y-=.092+up;u/=sc;
vec3 o=vec3(0.,.12,4.4),d=normalize(vec3(u*1.02,-2.05));d.yz=mat2(1.,.03,-.03,1.)*d.yz;mat3 m=rm();
float r=length(u*vec2(.8,1.));
vec3 c=vec3(.0042,.0042,.0045)+vec3(.0125,.0122,.012)*exp(-dot(u-vec2(-.12,.12),u-vec2(-.12,.12))*2.6);c+=gc*.007*exp(-r*r*5.);
float fl=-1.03;if(d.y<-.001){float t=(fl-o.y)/d.y;vec3 p=o+d*t;if(p.z>-3.6){float fd=smoothstep(-3.6,-.6,p.z)*exp(-p.x*p.x*.22);
float tx=.7+.6*fb(vec3(p.xz*vec2(2.4,5.),1.));vec3 fc=vec3(.0125,.0122,.012)*tx*(.35+1.3*exp(-dot(p.xz,p.xz)*.35));
float oc=1.-.85*exp(-dot(p.xz*vec2(1.25,3.2),p.xz*vec2(1.25,3.2))*1.1);fc*=oc;
fc+=gc*.03*exp(-length(p.xz-vec2(0.,.5))*1.9)*tx;
vec3 rd=vec3(d.x,-d.y,d.z)+vec3(0.,0.,(ns(vec3(p.xz*9.,2.))-.5)*.02);float nr;float q=tr(p*m,normalize(rd)*m,nr);
if(q>0.){vec3 rp=p*m+normalize(rd)*m*q;fc+=shade(rp,normalize(rd)*m,m)*MIRROR*exp(-q*1.5)*tx;}
c=mix(c,fc,fd);}}
float near;vec3 lo=o*m,ld=d*m;float t=tr(lo,ld,near);
if(t>0.)c=shade(lo+ld*t,ld,m);
c+=gc*.009*exp(-r*3.4);
c*=1.-.35*smoothstep(.55,1.35,length((FC()-.5*R)/R.y));
c=c*(2.51*c+.03)/(c*(2.43*c+.59)+.14);c=pow(c,vec3(.4545));
c+=(fract(sin(dot(FC(),vec2(12.9898,78.233)))*43758.5453)-.5)/160.;
fragColor=vec4(c,1.)*qt_Opacity;}
#endif
