#pragma once
#include "graphics.hpp"
#include <string_view>

// Five-pixel capitals and tabular digits for details on the 64x64 panel.
// Wide letters get their own widths to keep e.g. MON and WED legible.
namespace cp::caption {
inline int width(char c){
    if(c==' ')return 2;
    if(c=='M'||c=='W')return 5;
    if(c=='N')return 4;
    return c==':'||c=='.'?1:3;
}
inline int size(std::string_view s){
    int length=0;
    for(char c:s)length+=width(c)+1;
    return std::max(0,length-1);
}
inline int write(Frame& f,int x,int y,std::string_view s,Color c){
    constexpr std::string_view compact="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ:.-/";
    static constexpr const char* glyphs[]={
        "75557","26227","71747","71717","55711","74717","74757","71111","75757","75717",
        "25755","65656","74447","65556","74647","74644","74557","55755","72227","11152",
        "55655","44447","HRLHH","9DB99","75557","75744","75573","65655","74717","72222",
        "55557","55552","HHLLA","55255","55222","71247","01010","00001","00700","11244"
    };
    static_assert(compact.size()==std::size(glyphs));
    for(char ch:s){
        int w=width(ch);
        const auto i=compact.find(ch);
        if(i!=compact.npos)for(int j=0;j<5;j++){
            const char b=glyphs[i][j];
            const int bits=b<='9'?b-'0':b-'A'+10;
            for(int u=0;u<w;u++)if(bits&(1<<(w-1-u)))f.set(x+u,y+j,c);
        }
        x+=w+1;
    }
    return x;
}
inline void center(Frame& f,int x,int y,std::string_view s,Color c){
    write(f,x-size(s)/2,y,s,c);
}
inline std::string pair(int n){
    n=std::clamp(n,0,99);
    return {char('0'+n/10),char('0'+n%10)};
}
} // namespace cp::caption
