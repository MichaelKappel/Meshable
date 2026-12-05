#pragma once
#include "../app/frame.hpp"
#include <array>
namespace meshable::pager_display {
using Pixel=std::uint16_t;
constexpr Pixel rgb(unsigned r,unsigned g,unsigned b) noexcept {return static_cast<Pixel>(((r&248)<<8)|((g&252)<<3)|(b>>3));}
constexpr Pixel background=rgb(11,17,23), foreground=rgb(233,242,245), accent=rgb(142,224,183), amber=rgb(255,195,74), header=rgb(25,36,45), muted=rgb(151,171,184);
// Original compact 5x7 bitmap alphabet; one pixel wide and two high at 8x16 cells.
// Digits/letters and punctuation are explicit; unsupported bytes render as '?'.
inline constexpr std::array<std::array<std::uint8_t,7>,95> font=[]() constexpr {
    std::array<std::array<std::uint8_t,7>,95> f{};
    auto set=[&](char c,std::array<std::uint8_t,7> v){f[static_cast<unsigned>(c)-32]=v;};
    set('A',{14,17,17,31,17,17,17});set('B',{30,17,17,30,17,17,30});set('C',{14,17,16,16,16,17,14});set('D',{30,17,17,17,17,17,30});set('E',{31,16,16,30,16,16,31});set('F',{31,16,16,30,16,16,16});set('G',{14,17,16,23,17,17,15});set('H',{17,17,17,31,17,17,17});set('I',{14,4,4,4,4,4,14});set('J',{7,2,2,2,18,18,12});set('K',{17,18,20,24,20,18,17});set('L',{16,16,16,16,16,16,31});set('M',{17,27,21,21,17,17,17});set('N',{17,25,21,19,17,17,17});set('O',{14,17,17,17,17,17,14});set('P',{30,17,17,30,16,16,16});set('Q',{14,17,17,17,21,18,13});set('R',{30,17,17,30,20,18,17});set('S',{15,16,16,14,1,1,30});set('T',{31,4,4,4,4,4,4});set('U',{17,17,17,17,17,17,14});set('V',{17,17,17,17,17,10,4});set('W',{17,17,17,21,21,27,17});set('X',{17,17,10,4,10,17,17});set('Y',{17,17,10,4,4,4,4});set('Z',{31,1,2,4,8,16,31});
    set('a',{0,0,14,1,15,17,15});set('b',{16,16,22,25,17,17,30});set('c',{0,0,14,17,16,17,14});set('d',{1,1,13,19,17,17,15});set('e',{0,0,14,17,31,16,14});set('f',{6,9,8,28,8,8,8});set('g',{0,0,15,17,15,1,14});set('h',{16,16,22,25,17,17,17});set('i',{4,0,12,4,4,4,14});set('j',{2,0,6,2,2,18,12});set('k',{16,16,18,20,24,20,18});set('l',{12,4,4,4,4,4,14});set('m',{0,0,26,21,21,21,21});set('n',{0,0,22,25,17,17,17});set('o',{0,0,14,17,17,17,14});set('p',{0,0,30,17,30,16,16});set('q',{0,0,15,17,15,1,1});set('r',{0,0,22,25,16,16,16});set('s',{0,0,15,16,14,1,30});set('t',{8,8,30,8,8,9,6});set('u',{0,0,17,17,17,19,13});set('v',{0,0,17,17,17,10,4});set('w',{0,0,17,17,21,21,10});set('x',{0,0,17,10,4,10,17});set('y',{0,0,17,17,15,1,14});set('z',{0,0,31,2,4,8,31});
    set('0',{14,17,19,21,25,17,14});set('1',{4,12,4,4,4,4,14});set('2',{14,17,1,2,4,8,31});set('3',{30,1,1,14,1,1,30});set('4',{2,6,10,18,31,2,2});set('5',{31,16,16,30,1,1,30});set('6',{14,16,16,30,17,17,14});set('7',{31,1,2,4,8,8,8});set('8',{14,17,17,14,17,17,14});set('9',{14,17,17,15,1,1,14});
    set('!',{4,4,4,4,4,0,4});set('"',{10,10,10,0,0,0,0});set('#',{10,31,10,10,31,10,0});set('$',{4,15,20,14,5,30,4});set('%',{25,25,2,4,8,19,19});set('&',{12,18,20,8,21,18,13});set('\'',{4,4,8,0,0,0,0});set('(',{2,4,8,8,8,4,2});set(')',{8,4,2,2,2,4,8});set('*',{0,21,14,31,14,21,0});set('+',{0,4,4,31,4,4,0});set(',',{0,0,0,0,0,4,8});set('-',{0,0,0,31,0,0,0});set('.',{0,0,0,0,0,0,4});set('/',{1,2,2,4,8,8,16});set(':',{0,4,0,0,4,0,0});set(';',{0,4,0,0,4,4,8});set('<',{2,4,8,16,8,4,2});set('=',{0,0,31,0,31,0,0});set('>',{8,4,2,1,2,4,8});set('?',{14,17,1,2,4,0,4});set('@',{14,17,23,21,23,16,14});set('[',{14,8,8,8,8,8,14});set('\\',{16,8,8,4,2,2,1});set(']',{14,2,2,2,2,2,14});set('^',{4,10,17,0,0,0,0});set('_',{0,0,0,0,0,0,31});set('`',{8,4,2,0,0,0,0});set('{',{3,4,4,8,4,4,3});set('|',{4,4,4,4,4,4,4});set('}',{24,4,4,2,4,4,24});set('~',{0,0,9,22,0,0,0});return f;
}();
using Line=std::array<char,pager_app::Frame::cols+1>;
using Tile=std::array<Pixel,pager_app::Frame::width*16>;
inline void raster(const Line& line,std::size_t row,Tile& tile,bool focus) noexcept {
    const auto text=std::string_view(line.data(),pager_app::Frame::cols);
    const bool saver=row==0 && text.find("ENERGY SAVER ON")!=std::string_view::npos;
    tile.fill(row==0||focus?header:background);
    const auto color=saver?amber:row==0||focus?accent:row>=11?muted:foreground;
    // A trusted focused option has a leading textual marker in the host UI.
    // The pixel UI replaces that marker with a solid 4px rail and border.
    const bool marker=focus&&line[0]=='>';
    for(std::size_t col=marker?1:0;col<pager_app::Frame::cols && line[col];++col){
        unsigned c=static_cast<unsigned char>(line[col]);if(c<32||c>126)c='?';
        for(std::size_t y=0;y<7;++y)for(std::size_t x=0;x<5;++x)if(font[c-32][y]&(16u>>x)){
            auto p=(y*2+1)*pager_app::Frame::width+col*8+x+1;tile[p]=color;tile[p+pager_app::Frame::width]=color;
        }
    }
    if(focus){
        constexpr auto width=pager_app::Frame::width;
        // Non-color-only cue: edge rail plus top and bottom borders.
        for(std::size_t y=0;y<16;++y)for(std::size_t x=0;x<width;++x)
            if(y==0||y==15||x<4||x==width-1)tile[y*width+x]=accent;
    }
}
// One synchronous bounded strip per service call; port must consume/copy before return.
// Light output is separate from panel RAM; no bus/rail assumptions or hardware attachment.
class PanelPort {
public:
    virtual ~PanelPort()=default;
    virtual bool visible(bool on) noexcept=0;
    // Stage level while hidden; must not turn on the backlight by itself.
    virtual bool brightness(unsigned percent) noexcept=0;
    virtual bool write(std::size_t y,std::size_t height,const Pixel* pixels) noexcept=0;
};
class Presenter final {
public:
    explicit Presenter(PanelPort& port) noexcept:port_(port){}
    bool service(const pager_app::Frame& frame) noexcept {
        if(fault_)return false;
        if(frame.brightness<25||frame.brightness>100)return fail();
        if(!known_ || (frame.blank && visible_)){
            if(!port_.visible(false))return fail();
            known_=true;visible_=false;valid_.fill(false);bottom_=false;
            if(frame.blank)return true;
        }
        if(frame.blank)return true;
        // Clear the 14 remaining display rows, including on initial refresh.
        if(!bottom_){tile_.fill(background);if(!port_.write(208,14,tile_.data()))return fail();bottom_=true;return true;}
        for(std::size_t i=0;i<frame.rows;++i){
            const auto row=(cursor_+i)%frame.rows;
            if(valid_[row]&&cache_[row]==frame.lines[row]&&cached_focus_[row]==frame.focused[row])continue;
            raster(frame.lines[row],row,tile_,frame.focused[row]);
            if(!port_.write(row*16,16,tile_.data()))return fail();
            valid_[row]=true;cache_[row]=frame.lines[row];cached_focus_[row]=frame.focused[row];cursor_=(row+1)%frame.rows;return true;
        }
        if(level_!=frame.brightness){if(!port_.brightness(frame.brightness))return fail();level_=frame.brightness; }
        if(!visible_){if(!port_.visible(true))return fail();visible_=true;}
        return true;
    }
    bool fault()const noexcept{return fault_;}
    bool visible()const noexcept{return visible_;}
private:
    bool fail()noexcept{fault_=true;if(port_.visible(false))visible_=false;return false;}
    PanelPort& port_; Tile tile_{}; std::array<Line,pager_app::Frame::rows> cache_{};
    std::array<bool,pager_app::Frame::rows> valid_{},cached_focus_{};std::size_t cursor_{};unsigned level_{};bool known_{},visible_{},bottom_{},fault_{};
};
}
