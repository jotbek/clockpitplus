#include "light.hpp"

// A side-on reef. The bright parts are drawn on whole LEDs with dark key
// lines. Only surface highlights, caustics and glints use fractional light.
namespace cp {
namespace {
using namespace fx;
const Color ink{1,4,16}, white{246,255,255}, foam{116,249,255};
int px(float x){return int(std::lround(x));}
float cycle(float t,float span){return t-span*std::floor(t/span);}
float window(float a,float b,float t,float fade){
    return smooth((t-a)/fade)*smooth((b-t)/fade);
}
struct Point {
    float x,y;
    Point operator+(Point b)const{return {x+b.x,y+b.y};}
    Point operator-(Point b)const{return {x-b.x,y-b.y};}
    Point operator*(float s)const{return {x*s,y*s};}
};
Point toward(Point a,Point b,float u){return a+(b-a)*u;}
struct Key {float at;Point pos;};

// Timed Hermite paths keep the turns continuous and allow a long pause
// inside the rock followed by a much quicker dash across open water.
template<std::size_t N>
Point route(const Key (&keys)[N],float t){
    constexpr int n=int(N)-1;
    t=cycle(t,keys[n].at);
    int i=0;
    while(i+1<n && keys[i+1].at<=t)++i;
    auto tangent=[&](int j){
        auto a=keys[j?j-1:n-1],b=keys[j==n?1:j+1];
        float dt=b.at-a.at+(j==0||j==n?keys[n].at:0);
        return (b.pos-a.pos)*(.82f/dt);
    };
    float dt=keys[i+1].at-keys[i].at,u=(t-keys[i].at)/dt;
    return toward(keys[i].pos,keys[i+1].pos,smooth(u))
         + tangent(i)*(dt*u*(1-u)*(1-u))-tangent(i+1)*(dt*u*u*(1-u));
}

Point goldPath(float t){
    static constexpr Key keys[]={
        {0,{17,19}},{3,{38,16}},{4.6f,{51,23}},{6.4f,{33,28}},
        {7.9f,{16,35}},{9.2f,{9,47}},{11.4f,{8,49}},{12.3f,{12,46}},
        {14.3f,{29,31}},{16.2f,{46,34}},{18.5f,{51,43}},{20.5f,{44,35}},
        {22.6f,{29,25}},{25.1f,{12,27}},{27.5f,{28,16}},{29.7f,{55,12}},
        {31.7f,{37,24}},{35,{13,16}},{36.3f,{9,18}},{38,{17,19}}
    };
    return route(keys,t);
}
Point rubyPath(float t){
    static constexpr Key keys[]={
        {0,{43,34}},{2.5f,{27,39}},{5.7f,{11,30}},{9,{21,16}},
        {11.7f,{42,16}},{14,{57,32}},{16.5f,{51,41}},{18,{39,38}},
        {21,{25,31}},{22.5f,{18,41}},{24,{10,29}},{26,{30,20}},
        {28,{47,18}},{30,{59,32}},{32,{43,34}}
    };
    auto p=route(keys,t);
    float play=cycle(t,38);
    // Trail the butterflyfish, stop at the entrance and turn away. Later
    // reverse the lead for a race up toward the surface.
    float follow=window(2,11.8f,play,2);
    p=toward(p,goldPath(t-1.42f)+Point{0,-3},follow);
    p=toward(p,goldPath(t+1.10f)+Point{0,5},window(23,31,play,2));
    return p;
}
Point fishPos(int k,float t){
    Point p=k?rubyPath(t):goldPath(t);
    if(k){
        auto other=goldPath(t);
        // Change lanes on approach without jumping when a fish crosses
        // the other's centre line.
        float crowded=smooth((17-std::abs(p.x-other.x))/10);
        float desired=smooth((16-std::abs(p.y-other.y))/10);
        float side=2*smooth((p.y-other.y+5)/10)-1;
        p.y+=side*crowded*desired*7;
    }
    p.y+=.75f*std::sin(t*3.1f+2.7f*k);
    return p;
}

// The fish keep swimming under cover during the shark pass. Pick the
// refuge at the instant of the button press so the path never swaps sides.
Point swimmer(int k,float t,float age){
    Point p=fishPos(k,t);
    if(age<0||age>=8)return p;
    const auto start=fishPos(k,t-age);
    const auto end=fishPos(k,t-age+8);
    Point hide=k?Point{61,43}:Point{9,49};
    if(age<1.6f)return toward(start,hide,smooth(age/1.6f));
    return toward(hide,end,smooth((age-6.1f)/1.9f));
}

void water(Frame& f,float t,float alarm){
    f.clear();
    for(int x=0;x<64;++x){
        float wave=std::sin(.27f*x+1.81f*t)+.42f*std::sin(.58f*x-2.67f*t);
        int crest=2+px(wave);
        // Broad slanted rays, with empty water behind the sprites.
        float u=x+6*std::sin(t*.72f),tide=std::sin(.21f*x-.85f*t);
        for(int y=0;y<55;y++){
            float v=unit(1-y/25.f),dx=u+.49f*y;
            float beam=unit(1-std::abs(dx-23)*.14f)+.72f*unit(1-std::abs(dx-35)*.28f);
            float light=unit((11-y)*.11f+.13f*tide);
            float n=(.46f*light+.25f*beam)*v*v;
            if(n>.035f)f.set(x,y,scale({0,144*n,190*n},1-.55f*alarm));
        }
        f.set(x,crest,scale({76,233,252},.75f+.23f*tide));
        if((x+px(t*5))%8<4)f.set(x,crest+1,{13,115,192});
        if(wave>.65f)f.set(x,crest-1,foam);
    }
}
void bubble(Frame& f,float u,float v,int size){
    int x=px(u),y=px(v);
    if(size<2){f.set(x,y,{92,211,255});return;}
    f.set(x-1,y,{75,163,219});f.set(x+1,y,{28,152,221});
    f.set(x,y-1,foam);f.set(x,y+1,{34,109,194});
    if(size>2){f.set(x-1,y-1,white);f.set(x+1,y+1,{75,144,195});}
}
void bubbles(Frame& f,float t,float open,float alarm){
    for(int i=0;i<6;++i){
        float p=phase(t/(5.2f+1.8f*fx::random(i+47))+i*.231f);
        float x=8+2.5f*std::sin(p*10+2*i)+p*3;
        float y=42-39*p;
        if(p<.95f)bubble(f,x,y,i%3+1);
        else if(p<.98f)f.line(px(x)-1,3,px(x)+1,3,foam);
    }
    for(int i=0;i<5;++i){
        float p=phase(t/5.6f+i*.21f);
        if(open>.48f||p>.4f)
            bubble(f,51+2*std::sin(12*p+i),51-p*46,i%2+1);
    }
    if(alarm>.1f)for(int j=0;j<7;j++){
        float p=phase(.34f*t+fx::random(71+j));
        bubble(f,16+j*5+2*std::cos(p*12),54-49*p,1+j%2);
    }
}

// Solid pixel silhouettes, with alternating tail and fin poses. The dark
// band across the eye is part of the butterflyfish's markings.
Color coat(char ch){
    switch(ch){
    case 'Y':return {255,216,10};
    case 'L':return {255,248,96};
    case 'O':return {255,123,7};
    case 'W':return white;
    case 'R':return {255,49,46};
    case 'P':return {255,61,137};
    case 'M':return {187,12,101};
    case 'C':return foam;
    case 'B':return {40,142,255};
    case 'V':return {134,72,247};
    case 'T':return {7,237,192};
    default:return ink;
    }
}
template<std::size_t n>
void sprite(Frame& f,int x,int y,int dir,const char*const (&shape)[n]){
    for(std::size_t j=0;j<n;++j)
        for(int i=0;shape[j][i];++i)if(shape[j][i]!='.')
            f.set(x+dir*i,y+int(j),coat(shape[j][i]));
}
void fish(Frame& f,int kind,float t,float age){
    Point p=swimmer(kind,t,age);
    Point v=swimmer(kind,t+.12f,age<0?age:age+.12f)-swimmer(kind,t-.12f,age<0?age:age-.12f);
    const int dir=v.x<0?-1:1;
    const int x=px(p.x),y=px(p.y);
    int stroke=px(std::sin(t*(kind?12:9)+kind*1.7f));
    // Fold the caudal fin into a narrower profile on tight turns.
    int span=std::abs(v.x)<.65f?1:stroke==0?4:3;
    int tail=x-dir*(kind?4:5),tilt=std::clamp(px(-.48f*v.y),-2,2);
    for(int k=0;k<span;k++){
        int r=(k==span-1&&span>1)?2:k>0?1:0;
        int h=y+tilt+(k*stroke)/2;
        for(int j=-r;j<=r;++j){
            Color c=kind?(j<0?Color{255,96,43}:Color{245,32,137}):
                         (k==span-1?Color{255,216,31}:Color{255,130,16});
            if(!j&&k==span-1)continue;
            f.set(tail-k*dir,h+j,c);
        }
    }
    static const char*const gold[]={
        "...#OLY......",
        "..#LYLL#W....",
        ".#LY#YY#WY...",
        "#LYY#YY#WYY..",
        "#YYY#YY#WWLY.",
        "#OYY#YY#W#YYO",
        ".OOY#YY#WYY..",
        "..OO#YY#WO...",
        "...#OYYY.....",
        "....OOY......"
    };
    static const char*const ruby[]={
        "..MMP........",
        "...PPORR.....",
        ".PRROOOLW....",
        "RRRWOORWWO...",
        "RWWWRRRO#RY..",
        ".MMPRRRRRO...",
        "...MMPPW.....",
        "....MP......."
    };
    if(!kind){
        sprite(f,x-5*dir,y-5,dir,gold);
        f.line(x,y,x-2*dir,y+stroke,white);
        f.set(x+5*dir,y,ink);
        f.set(x+5*dir,y-1,white);
        f.set(x+4*dir,y,ink);
    }else{
        sprite(f,x-4*dir,y-4,dir,ruby);
        f.set(x-dir,y+1,{255,174,91});f.set(x-2*dir,y+1+stroke,{255,123,58});
    }
    if(age<0 && std::abs(v.x)<.55f && std::cos(t*6)>.4f)
        f.set(x+(kind?6:8)*dir,y,{255,129,67});
}

void school(Frame& f,float t,float age){
    // Three passes at different heights, including a split around the arch.
    float p=cycle(t+7,51);
    int lap=int(p/17),dir=lap==1?-1:1;
    float u=cycle(p,17)/17;
    float x0=105*u-7+3*std::sin(12*u);
    if(dir<0)x0=63-x0;
    float level=lap==0?10:lap==1?21:15;
    for(int i=0;i<5;i++){
        float x=x0-dir*(i*6.4f+1.25f*std::sin(t*2.7f-.8f*i));
        float y=level+2.7f*std::sin(.95f*t-i*.51f)+(i%2?2:-2);
        if(age>=0){
            float evade=window(0,8,age,1.17f);
            x+=evade*dir*12;
            y-=(level+9+i)*evade;
        }
        int a=px(x),b=px(y);
        f.line(a-dir*2,b,a+dir,b,{31,219,251});
        f.set(a,b-1,{90,164,255});f.set(a+dir,b,white);
        f.set(a-2*dir,b+1,{251,43,86});f.set(a-dir,b+1,{245,45,68});
        f.set(a-3*dir,b+px(.74f*std::sin(8*t+i)),{255,144,45});
    }
}

// A slower striped angelfish hovers near the sand between crossings.
// The two ventral filaments bend in the wake rather than moving as a block.
void angel(Frame& f,float t,float alarm){
    float age=cycle(t+3,33);
    if(age>25)return;
    static constexpr Key swim[]={
        {0,{-10,29}},{3,{25,37}},{6,{37,42}},{8,{47,39}},
        {11,{38,30}},{14,{37,19}},{17,{29,16}},{21,{15,26}},
        {25,{-10,33}},{33,{-10,29}}
    };
    auto p=route(swim,age);
    p.y+=std::sin(t*3);
    p.x-=alarm*78;
    int x=px(p.x),y=px(p.y);
    int d=alarm>.05f?-1:age<8?1:-1;
    static const char*const body[]={
        "...C......",
        "....B.....",
        "....BC....",
        "...BCTB...",
        "..V#TW#W..",
        ".B#CTW#WW.",
        "VB#TTW#W#C",
        ".V#CBW#CT.",
        "..B#CB#B..",
        "...VBCB...",
        "...VB.....",
        "...B......"
    };
    const int beat=px(std::sin(t*9)),tail=x-5*d;
    f.line(tail,y,tail-2*d,y-2+beat,{36,181,255});
    f.line(tail,y,tail-2*d,y+2+beat,{71,103,238});
    f.line(tail-2*d,y-1+beat,tail-2*d,y+1+beat,{44,125,225});
    sprite(f,x-5*d,y-6,d,body);
    f.line(x,y+3,x-d,y+6,foam);
    f.line(x-d,y+6,x-3*d,y+6+px(std::cos(t*3)),{62,181,230});
}

void puffer(Frame& f,float t,float alarm){
    float age=cycle(t+29,53);
    if(age>13)return;
    const float growth=window(3.3f,9.3f,age,1.1f);
    int r=3+px(3*growth);
    int x=px(72-31*window(0,13,age,3.8f)+5*std::sin(.68f*age)+32*alarm);
    int y=px(29+4*std::sin(1.5f*t)-growth*7);
    int d=age<8?-1:1;
    for(int i=0;i<12;i++){
        float a=tau*i/12;
        int u=px((r+1)*std::cos(a)),v=px((r+1)*std::sin(a));
        if(growth>.5f)f.set(x+u,y+v,{255,214,58});
    }
    f.line(x-(r+1)*d,y-1,x-(r+1)*d,y+1,{255,112,23});
    f.disc(x,y,r,{250,147,12});
    for(int i=-r;i<=r;++i)for(int j=-r;j<=r;++j)if(i*i+j*j<=r*r){
        if(j>=1)f.set(x+i,y+j,{255,246,173});
        else if((i+2*j+12)%4==0)f.set(x+i,y+j,{169,67,48});
    }
    f.rect(x+(r-2)*d-1,y-2,2,2,white);
    f.set(x+(r-2)*d,y-1,ink);
    f.set(x+r*d,y,ink);
    f.set(x+r*d,y+1,{255,78,87});
}

void shark(Frame& f,float a){
    if(a<.88f||a>7.23f)return;
    // The top of the tail leads the lower lobe in the lateral stroke.
    float u=(a-.88f)/6.35f;
    int cx=px(-26+118*u),cy=px(28+3*std::cos(5.2f*u)+1.2f*std::sin(a*2));
    int beat=px(2*std::sin(a*5));
    const Color fin{33,106,177},rim{92,210,255},back{62,153,220};
    for(int j=-10;j<=7;++j){
        int shift=j<0?(-j*7)/10:j;
        int width=std::max(1,5-std::abs(j)/2);
        int x=cx-14-shift+beat;
        f.line(x-width,cy+j,x,cy+j,j<=0?back:fin);
        f.set(x,cy+j,rim);
    }
    for(int j=0;j<=9;j++){
        int x=cx-5+j*7/10;
        f.line(x-j/2,cy-14+j,x+j/3,cy-14+j,fin);
        f.set(x+j/3,cy-14+j,rim);
    }
    for(int i=-16;i<=20;i++){
        int x=cx+i;
        float z=(i-4)/18.f;
        float shape=std::max(0.f,1-z*z);
        int top=px(1+5*shape),base=px(1+5*shape);
        for(int j=-top;j<=base;j++){
            Color c=j==-top?rim:j<-1?back:j<2?fin:Color{190,240,255};
            if(j==base&&i>0)c=white;
            f.set(x,cy+j,c);
        }
    }
    for(int j=0;j<9;j++){
        int w=7-j*3/4;
        f.line(cx-2-j,cy+2+j,cx-2-j+w,cy+2+j,{35,88,160});
        f.set(cx-2-j+w,cy+2+j,{93,192,241});
    }
    for(int x:{4,6,8})f.line(cx+x,cy-1,cx+x-1,cy+2,ink);
    f.rect(cx+13,cy-2,3,2,ink);f.set(cx+14,cy-2,{255,182,32});
    f.line(cx+10,cy+1,cx+13,cy+3,ink);
    f.line(cx+13,cy+3,cx+20,cy+1,ink);
    for(int x=12;x<19;x+=2)f.set(cx+x,cy+2,white);
    f.set(cx+18,cy-1,ink);
}

void blade(Frame& f,int foot,int bottom,int height,float angle,float t,bool bright){
    int prev=foot;
    for(int h=0;h<=height;h++){
        float p=h/float(height);
        int x=foot+px(p*(4*angle+2.35f*std::sin(p*5+angle*6+1.6f*t)));
        int y=bottom-h;
        int w=h>2&&h<height-2?1:0;
        f.line(prev,y,x,y,bright?Color{3,167,108}:Color{17,105,107});
        if(w)f.set(x+1,y,bright?Color{9,208,120}:Color{8,113,127});
        if(bright&&p>.36f)f.set(x,y,mix({17,204,120},{156,255,86},p));
        if(h==height-1)f.set(x,y,bright?Color{189,255,109}:Color{12,185,171});
        prev=x;
    }
}
void sand(Frame& f,float t){
    for(int x=0;x<64;x++){
        int surface=55+px(1.45f*std::sin(.1f*x-1.6f));
        for(int y=surface;y<=63;y++){
            float v=fx::random(x*64+y);
            Color c={55,33,66};
            if(y==surface)c=mix({173,96,65},{254,204,108},v);
            else if(y<surface+3)c=v>.55f?Color{187,94,83}:Color{120,62,81};
            else if(v>.85f)c=mix({118,66,79},{250,161,96},v);
            else if(v<.18f)c={82,44,74};
            f.set(x,y,c);
        }
    }
    for(int i=0;i<6;i++)blade(f,55+i*2,56,17+i*3,(i-1)*.52f-1,t*.84f,false);
    for(int i=0;i<4;i++)blade(f,2+i*3,50,13+(i*11)%23,-.81f+i*.41f,t,false);
}
void cave(Frame& f,float t,float alarm,bool occupied){
    // A solid arch occludes the swimmer. Only its central opening is clear.
    for(int x=0;x<22;x++){
        int top=39+px(.055f*(x-9)*(x-9)+1.4f*std::sin(x*.75f));
        if(x>17)top+=x-17;
        int arch=45+px(.16f*(x-9)*(x-9));
        for(int y=top;y<56;y++){
            if(y>=arch&&x>=4&&x<=14)continue;
            int row=y-top;
            float spot=fx::random((x/3)+73*(y/3));
            Color rock=row==0?Color{154,153,252}:row<3?Color{102,87,190}:
                spot>.6f?Color{81,59,153}:Color{47,37,105};
            if(x<16&&row>2&&arch-y<=2)rock={26,13,63};
            f.set(x,y,rock);
        }
    }
    // A shy octopus peeks out, blinks and waves one tentacle.
    float show=window(0,8,cycle(t+3,23),1.25f)*(1-alarm);
    if(!occupied&&show>0){
        int y=px(57-7*show);
        if(y<55){
            for(int j=0;j<4;j++)f.set(6+j*2,std::min(55,y+3+px(.65f*std::sin(t*6+j))),{209,69,252});
            f.disc(9,y,3,{175,38,216});
            f.line(8,y-2,10,y-2,{255,137,233});
            if(cycle(t+.84f,4.7f)>.24f){
                f.rect(7,y-1,2,2,white);f.rect(10,y-1,2,2,white);
                f.set(8,y,ink);f.set(11,y,ink);
            }
            f.line(12,y+2,14,y+px(std::sin(t*5)),{251,91,224});
        }
    }
    for(int j=0;j<3;j++)blade(f,2+j*2,42,12+j*4,-.5f+j*.52f,t,true);
    // Small branching red coral growing on top of the rock.
    for(int i=0;i<4;i++){
        int x=13+(i-1)*2,y=35+(i*5)%4;
        f.line(14,41,x,y,{255,77,85});
        f.line(x,y,x,y-2,{255,116,112});
        f.set(x,y-2,{255,182,156});
    }
}
void clam(Frame& f,float open){
    int x=52,y=54;
    int lift=px(5*open);
    for(int i=-5;i<=5;i++){
        int v=std::abs(i);
        int h=v>4?0:v>2?1:2;
        f.line(x+i,y,x+i,y+h,{176,39,181});
        f.set(x+i,y,{255,146,224});
        if(!(i%2))f.set(x+i,y+h,{240,84,252});
        int top=y-1-lift*(i+6)/11;
        for(int j=0;j<=h;j++)f.set(x+i,top-j,j==h?Color{182,112,255}:Color{105,54,190});
    }
    if(lift>=2){
        f.disc(x+1,y-2,1,white);
        if(open>.9f)glint(f,x+1,y-2,{164,233,255},.76f*open);
    }
}
void crab(Frame& f,float t,float alarm){
    static constexpr Key walk[]={
        {0,{30,0}},{2.5f,{41,0}},{6,{42,0}},{8,{32,0}},
        {10,{22,0}},{14,{24,0}},{17,{40,0}},{20,{38,0}},
        {23,{26,0}},{26,{30,0}}
    };
    float pace=cycle(t,26);
    int x=px(route(walk,t).x),y=55+px(8*alarm);
    if(alarm>.91f)return;
    const Color red{255,54,34},light{255,134,42},shade{177,24,46};
    // Keep an unlit keyline between the orange shell and the sand.
    f.rect(x-5,y-2,11,6,ink);
    f.rect(x-4,y-2,9,4,red);f.rect(x-3,y-3,7,2,light);
    f.line(x-3,y+1,x+3,y+1,shade);
    f.line(x-1,y,x+1,y,ink);
    f.set(x+1,y-1,ink);
    for(int d:{-1,1}){
        int eye=x+2*d;
        f.line(eye,y-2,eye,y-5,red);
        if(cycle(t+.61f,5.3f)>.21f){
            f.rect(eye-1,y-5,2,2,white);
            f.set(eye-1+(pace<6),y-4,ink);
        }else f.line(eye-1,y-4,eye,y-4,shade);
        for(int i=0;i<3;i++){
            int u=x+d*(3+i),k=px(.8f*std::sin(12*t+i*3+d));
            f.set(u,y+1,red);
            f.line(u,y+2,u+d,y+3+k,i==2?light:red);
        }
        int reach=(d==1?window(2,7,pace,1):window(10,15,pace,1))>.5f?2:0;
        int claw=x+7*d,h=y-2-reach-px(std::sin(4*t+d));
        f.line(x+4*d,y,x+6*d,h+1,red);
        f.rect(claw-1,h-1,3,2,red);f.set(claw,h-1,light);
        f.set(claw+d,h-2,light);
        if(std::sin(8*t+d)>.15f)f.set(claw-d,h-2,red);
        else f.set(claw,h-2,red);
    }
}
void snail(Frame& f,float t){
    float age=cycle(t+18,79);
    if(age>=37)return;
    int x=px(-5+2*age),y=61;
    f.line(x-2,y+1,x+3,y+1,{240,132,90});
    f.disc(x,y-1,2,{84,164,218});
    f.set(x,y-1,{32,53,169});f.set(x,y-2,foam);
    f.set(x+3,y,{239,193,101});f.set(x+4,y-1,white);
}
} // namespace

void aquarium(Frame& f,const Input& input){
    const float t=float(input.ms%86400000)*.001f;
    const float a=input.boost_ms>=8000 ? -1.f : input.boost_ms*.001f;
    const float alarm=window(0,8,a,1.56f);
    const float open=window(0,6.6f,cycle(t+1,15),1.7f)*(1-alarm);
    water(f,t,alarm);
    sand(f,t);
    bubbles(f,t,open,alarm);
    school(f,t,a);
    angel(f,t,alarm);
    fish(f,1,t,a);
    fish(f,0,t,a);
    puffer(f,t,alarm);
    shark(f,a);
    Point buddy=swimmer(0,t,a);
    cave(f,t,alarm,buddy.x<19&&buddy.y>39);
    for(int i=0;i<5;i++)blade(f,56+i*2,56,16+(i*7)%21,-1+i*.36f,t+.2f*i,true);
    clam(f,open);
    crab(f,t,alarm);
    snail(f,t);
}
} // namespace cp
