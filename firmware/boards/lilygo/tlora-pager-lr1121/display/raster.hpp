#pragma once
#include "../app/frame.hpp"
#include "brand_mark.hpp"
#include <array>
#include <algorithm>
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
// A four-scanline strip bounds RAM and synchronous port work. Full tile
// remains a host convenience; both paths use the same coordinate renderer.
constexpr std::size_t strip_rows=4;
// Place the 13x13 emblem in the existing 14-pixel unused footer, never in text rows.
constexpr std::size_t brand_x=pager_app::Frame::width-brand::size-6;
constexpr std::size_t brand_y=pager_app::Frame::rows*16;
static_assert(brand_y+brand::size<pager_app::Frame::height);
inline void raster_footer(std::size_t y,std::size_t count,Pixel* pixels) noexcept {
    constexpr auto width=pager_app::Frame::width;
    std::fill_n(pixels,width*count,background);
    for(std::size_t sy=0;sy<count;++sy)if(y+sy>=brand_y&&y+sy<brand_y+brand::size)
        for(std::size_t x=0;x<brand::size;++x)
            pixels[sy*width+brand_x+x]=brand::pixel(x,y+sy-brand_y,pixels[sy*width+brand_x+x]);
}
using Strip=std::array<Pixel,pager_app::Frame::width*strip_rows>;
template<std::size_t N>
inline void raster_rows(const Line& line,std::size_t row,std::array<Pixel,N>& pixels,
                        std::size_t first,bool focus) noexcept {
    constexpr auto width=pager_app::Frame::width;
    static_assert(N%width==0 && N/width<=16);
    constexpr auto height=N/width;
    if(first>16-height){pixels.fill(background);return;}
    const auto text=std::string_view(line.data(),pager_app::Frame::cols);
    const bool saver=row==0 && text.find("ENERGY SAVER ON")!=std::string_view::npos;
    pixels.fill(row==0||focus?header:background);
    const auto color=saver?amber:row==0||focus?accent:row>=11?muted:foreground;
    const bool marker=focus&&line[0]=='>';
    for(std::size_t col=marker?1:0;col<pager_app::Frame::cols && line[col];++col){
        unsigned c=static_cast<unsigned char>(line[col]);if(c<32||c>126)c='?';
        for(std::size_t sy=0;sy<height;++sy){
            const auto y=first+sy;
            if(y<1||y>14)continue;
            for(std::size_t x=0;x<5;++x)if(font[c-32][(y-1)/2]&(16u>>x))
                pixels[sy*width+col*8+x+1]=color;
        }
    }
    if(focus){
        for(std::size_t sy=0;sy<height;++sy)for(std::size_t x=0;x<width;++x)
            if(first+sy==0||first+sy==15||x<4||x==width-1)pixels[sy*width+x]=accent;
    }
}
inline void raster(const Line& line,std::size_t row,Tile& tile,bool focus) noexcept {
    raster_rows(line,row,tile,0,focus);
}
// One synchronous bounded strip per service call; port must consume/copy before return.
// Light output is separate from panel RAM; no bus/rail assumptions or hardware attachment.
enum class PixelWrite { complete, deferred, fault };
class PanelPort {
public:
    virtual ~PanelPort()=default;
    virtual bool healthy() noexcept{return true;}
    virtual bool visible(bool on) noexcept=0;
    // Stage level while hidden; must not turn on the backlight by itself.
    virtual bool brightness(unsigned percent) noexcept=0;
    // Deferred means no pixel effect and no retained ownership or pointer.
    // Complete means synchronous consumption and release; fault is uncertain.
    virtual PixelWrite write(std::size_t y,std::size_t height,const Pixel* pixels) noexcept=0;
};
class Presenter final {
public:
    explicit Presenter(PanelPort& port) noexcept:port_(port){}
    Presenter(const Presenter&)=delete;
    Presenter& operator=(const Presenter&)=delete;
    static constexpr std::size_t max_write_rows=strip_rows;
    static constexpr std::size_t full_refresh_writes= (pager_app::Frame::rows*16+strip_rows-1)/strip_rows +
        (pager_app::Frame::height-pager_app::Frame::rows*16+strip_rows-1)/strip_rows;
    bool service(const pager_app::Frame& frame) noexcept {
        if(fault_)return false;
        if(!port_.healthy())return fail();
        if(frame.brightness<25||frame.brightness>100)return fail();
        if(!known_ || frame.blank){
            if((!known_||visible_)&&!port_.visible(false))return fail();
            known_=true;visible_=false;valid_.fill(false);bottom_rows_=0;partial_=false;offset_=0;cursor_=0;
            if(frame.blank)return true;
        }
        // Clear the 14 remaining display rows without a full-height tile.
        constexpr auto bottom_start=pager_app::Frame::rows*16;
        constexpr auto bottom_height=pager_app::Frame::height-bottom_start;
        if(bottom_rows_<bottom_height){
            const auto count=std::min(strip_rows,bottom_height-bottom_rows_);
            raster_footer(bottom_start+bottom_rows_,count,strip_.data());
            const auto result=port_.write(bottom_start+bottom_rows_,count,strip_.data());
            if(result==PixelWrite::deferred)return true;
            if(result!=PixelWrite::complete)return fail();
            bottom_rows_+=count;return true;
        }
        // Finish a coherent captured text row, even if the caller's reusable
        // frame changes between calls. Cache only after the last checked strip.
        // The next scan notices newer content; blanking cancels immediately.
        if(!partial_){
            for(std::size_t i=0;i<frame.rows;++i){
                const auto row=(cursor_+i)%frame.rows;
                if(valid_[row]&&cache_[row]==frame.lines[row]&&cached_focus_[row]==frame.focused[row])continue;
                row_=row;staged_=frame.lines[row];staged_focus_=frame.focused[row];offset_=0;partial_=true;break;
            }
        }
        if(partial_){
            raster_rows(staged_,row_,strip_,offset_,staged_focus_);
            const auto result=port_.write(row_*16+offset_,strip_rows,strip_.data());
            if(result==PixelWrite::deferred)return true;
            if(result!=PixelWrite::complete)return fail();
            offset_+=strip_rows;
            if(offset_==16){
                valid_[row_]=true;cache_[row_]=staged_;cached_focus_[row_]=staged_focus_;
                cursor_=(row_+1)%frame.rows;partial_=false;
            }
            return true;
        }
        if(level_!=frame.brightness){if(!port_.brightness(frame.brightness))return fail();level_=frame.brightness;}
        if(!visible_){if(!port_.visible(true))return fail();visible_=true;}
        return true;
    }
    bool fault()const noexcept{return fault_;}
    bool visible()const noexcept{return visible_;}
private:
    bool fail()noexcept{fault_=true;if(port_.visible(false))visible_=false;return false;}
    PanelPort& port_; Strip strip_{}; std::array<Line,pager_app::Frame::rows> cache_{};Line staged_{};
    std::array<bool,pager_app::Frame::rows> valid_{},cached_focus_{};
    std::size_t cursor_{},row_{},offset_{},bottom_rows_{};unsigned level_{};
    bool known_{},visible_{},fault_{},partial_{},staged_focus_{};
};
}
