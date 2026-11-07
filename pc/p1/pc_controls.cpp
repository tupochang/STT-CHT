#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <GL/gl.h>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <cstdio>
#include <algorithm>
#include "psx_sdl.h"
#include "psx_keybinds.h"
#include "pc_settings.h"
extern "C" {
#include "host_overlay.h"
#include "psx_memory.h"
#include "func_override.h"
#include "cpu_state.h"
#include "host_osd.h"
#include "savestate.h"
#include "mod_plugins.h"
int psx_presentation_fast_forward(void);
uint64_t stt_pc_dialogue_wait(void);
}
#include "core_panel.h"
#include "cheat_engine.h"
namespace {
struct Controls {
    std::mutex mutex;
    bool open=false,loaded=false,rebind=false,pause_only=false;
    size_t selected=0;
    int tab=0,slot=0;
    int speed=std::clamp(stt_pc::read_setting(L"FastForwardSpeed",4),2,8);
    int resolution=std::clamp(stt_pc::read_setting(L"StartupResolution",1),1,4);
    bool auto_read=false,mouse=false;
    uint64_t wait_key=0,wait_since=0,auto_until=0,wheel_until=0;
    uint32_t wheel_button=0;
    std::wstring status;
    std::vector<stt_cheats::Cheat> cheats;
};
Controls& controls(){static Controls c;return c;}
void load(Controls& c){if(c.loaded)return;c.loaded=true;wchar_t path[MAX_PATH];GetModuleFileNameW(nullptr,path,MAX_PATH);
    std::ifstream f(std::filesystem::path(path).parent_path()/L"stt2001.cht");c.cheats=stt_cheats::parse(f);
    std::fprintf(stderr,"STT_PC cheats loaded=%zu (default off)\n",c.cheats.size());}
std::wstring wide(const std::string& t){int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,t.data(),int(t.size()),nullptr,0);
    std::wstring w(n,L' ');if(n)MultiByteToWideChar(CP_UTF8,0,t.data(),int(t.size()),w.data(),n);return w;}
constexpr const wchar_t* tab_names[]={L"畫面與文字",L"顯示與聲音",L"遊戲",L"按鍵設定",L"金手指"};
constexpr int buttons[]={PSX_KB_CIRCLE,PSX_KB_CROSS,PSX_KB_TRIANGLE,PSX_KB_SQUARE,
    PSX_KB_L1,PSX_KB_R1,PSX_KB_L2,PSX_KB_R2,PSX_KB_START,PSX_KB_SELECT,
    PSX_KB_UP,PSX_KB_DOWN,PSX_KB_LEFT,PSX_KB_RIGHT};
constexpr const wchar_t* button_names[]={L"○ 確定",L"× 取消",L"△",L"□",L"L1",L"R1",L"L2",L"R2",
    L"START",L"SELECT",L"↑",L"↓",L"←",L"→"};
const wchar_t* on_off(bool value){return value?L"開":L"關";}
std::vector<std::wstring> menu_rows(const Controls& c) {
    switch(c.tab){
    case 0: return {L"對白語言（下一段起）   "+std::wstring(stt_pc::chinese_dialogue()?L"繁體中文":L"日文"),
        L"繁中對白字號   "+std::to_wstring(stt_pc::dialogue_size())+L"%",
        L"自動閱讀   "+std::wstring(on_off(c.auto_read))};
    case 1: {
        PsxHostVideoSettings video{};psx_video_current(&video);
        return {L"啟動解析度（重開生效）   ×"+std::to_wstring(c.resolution),
            L"全螢幕   "+std::wstring(on_off(video.fullscreen!=0)), L"音量   "+std::to_wstring(host_volume_get())+L"%"};
    }
    case 2: return {L"加速倍率   ×"+std::to_wstring(c.speed),
        L"加速   "+std::wstring(on_off(psx_presentation_fast_forward()!=0)),
        L"即時存檔   第 "+std::to_wstring(c.slot+1)+L" 格",
        L"讀取即時存檔   第 "+std::to_wstring(c.slot+1)+L" 格",
        L"滑鼠控制   "+std::wstring(on_off(c.mouse))};
    case 3: {
        std::vector<std::wstring> rows;
        for(size_t i=0;i<std::size(buttons);++i)
            rows.push_back(std::wstring(button_names[i])+L"   "+wide(SDL_GetScancodeName(psx_keybinds_get_button(1,buttons[i]))));
        rows.push_back(L"恢復預設按鍵");
        return rows;
    }
    default: {
        std::vector<std::wstring> rows;
        for(const auto& item:c.cheats)
            rows.push_back(std::wstring(!item.supported?L"[不支援] ":item.enabled?L"[開] ":L"[關] ")+wide(item.name));
        return rows;
    }
    }
}
void draw_menu(int width,int height,void*){
    auto& c=controls();std::unique_lock<std::mutex> lock(c.mutex,std::try_to_lock);if(!lock||!c.open)return;
    constexpr int W=800,H=620;HDC dc=CreateCompatibleDC(nullptr);BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth=W;bi.bmiHeader.biHeight=-H;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;void* bits=nullptr;
    HBITMAP bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);if(!bitmap){DeleteDC(dc);return;}
    auto old=SelectObject(dc,bitmap);RECT rect{0,0,W,H};HBRUSH bg=CreateSolidBrush(RGB(16,24,34));FillRect(dc,&rect,bg);DeleteObject(bg);
    HFONT font=CreateFontW(-25,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,NONANTIALIASED_QUALITY,DEFAULT_PITCH,L"Microsoft JhengHei");auto oldFont=SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);
    auto line=[&](int y,const std::wstring& text,COLORREF color){SetTextColor(dc,color);TextOutW(dc,22,y,text.data(),int(text.size()));};
    line(15,L"STT2001 設定",RGB(255,222,110));
    for(int tab=0;tab<5;++tab){
        SetTextColor(dc,tab==c.tab?RGB(255,222,110):RGB(175,190,205));
        TextOutW(dc,22+tab*151,54,tab_names[tab],int(wcslen(tab_names[tab])));
    }
    const auto rows=menu_rows(c);
    const size_t first=c.selected>=10?c.selected-9:0;
    for(size_t i=first;i<rows.size()&&i<first+10;++i){
        const int y=104+int(i-first)*39;
        if(i==c.selected){
            RECT highlight{12,y-2,W-12,y+33};
            HBRUSH brush=CreateSolidBrush(RGB(40,67,57));FillRect(dc,&highlight,brush);DeleteObject(brush);
        }
        line(y,rows[i],i==c.selected?RGB(255,230,100):RGB(240,240,240));
    }
    line(512,c.rebind?L"按下新按鍵，Esc 取消":c.status,RGB(255,222,110));
    line(550,L"↑↓ 選擇　←→ 調整　Enter 確認　PgUp/PgDn 換頁",RGB(170,185,200));
    line(582,L"F1/Esc 返回　F5/F9 存讀　F6 存檔選單　F7 中日切換",RGB(170,185,200));
    GdiFlush();std::vector<unsigned char> pixels(W*H*4);auto src=static_cast<unsigned char*>(bits);
    for(size_t i=0;i<pixels.size();i+=4){pixels[i]=src[i+2];pixels[i+1]=src[i+1];pixels[i+2]=src[i];pixels[i+3]=255;}
    SelectObject(dc,oldFont);DeleteObject(font);SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
    static PanelGL panel;int w=std::min(width,static_cast<int>(height*W/double(H))),h=w*H/W;
    panel.image(width,height,pixels.data(),W,H,(width-w)/2,(height-h)/2,w,h);
}
int pad_transform(const PSXModPadFrame*,PSXModPadOutput* out) {
    auto& c=controls();
    if(psx_host_ui_capture_active()||psx_host_pause_depth()||!SDL_GetKeyboardFocus())return 0;
    if(out->type!=PSX_MOD_PAD_DIGITAL&&out->type!=PSX_MOD_PAD_DUALSHOCK)return 0;
    const auto now=SDL_GetTicks();
    uint32_t press=0;
    if(c.auto_read&&now<c.auto_until)press|=0x2000;
    if(c.mouse){
        const auto mouse=SDL_GetMouseState(nullptr,nullptr);
        if(mouse&SDL_BUTTON_LMASK)press|=0x2000;
        if(mouse&SDL_BUTTON_RMASK)press|=0x4000;
        if(mouse&SDL_BUTTON_MMASK)press|=0x0008;
        if(now<c.wheel_until)press|=c.wheel_button;
    }
    out->buttons&=~press;
    return press!=0;
}
bool register_pad() {
    const PSXModPadTransform transform{sizeof(PSXModPadTransform),
        PSX_MOD_PAD_TYPE_BIT(PSX_MOD_PAD_DIGITAL)|PSX_MOD_PAD_TYPE_BIT(PSX_MOD_PAD_DUALSHOCK),
        PSX_MOD_PAD_DIGITAL,pad_transform};
    return psx_mod_set_pad_transform(0,&transform)!=0;
}
void toggle_language(Controls& c) {
    const bool chinese=!stt_pc::chinese_dialogue().load();
    if(stt_pc::write_setting(L"ChineseDialogue",chinese)){
        stt_pc::chinese_dialogue().store(chinese);
        c.status=chinese?L"下一段使用繁體中文":L"下一段使用日文";
    }else c.status=L"無法儲存對白語言";
}
void close_menu(Controls& c) {
    {std::lock_guard<std::mutex> lock(c.mutex);c.open=false;c.rebind=false;}
    psx_host_overlay_set_draw_cb(nullptr,nullptr);
    psx_host_set_ui_capture(0);
    psx_host_pause_pop();
}
bool request_state(Controls& c,bool save) {
    if(!save&&!savestate_slot_exists(c.slot)){c.status=L"這個存檔格是空的";return false;}
    const int accepted=save?savestate_request_save(c.slot):savestate_request_load(c.slot);
    c.status=accepted?L"已送出存讀檔要求":L"目前無法存讀檔";
    return accepted!=0;
}
bool reserved_key(SDL_Keycode key) {
    return key==SDLK_F1||key==SDLK_F5||key==SDLK_F6||key==SDLK_F7||key==SDLK_F9||
        key==SDLK_SPACE||key==SDLK_TAB||key==SDLK_LSHIFT||key==SDLK_P||key==SDLK_PAGEUP||key==SDLK_PAGEDOWN;
}
int input(const void* data,void*){
    const auto& e=*static_cast<const SDL_Event*>(data);
    auto& c=controls();
    if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST){c.wait_key=0;c.auto_until=0;c.wheel_until=0;}
    if(!c.open && e.type==SDL_EVENT_MOUSE_WHEEL && c.mouse && e.wheel.y!=0){
        const float direction=e.wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-e.wheel.y:e.wheel.y;
        c.wheel_button=direction>0?0x0010:0x0040;
        c.wheel_until=SDL_GetTicks()+85;
        return 1;
    }
    if(e.type!=SDL_KEYDOWN)
        return c.open&&(e.type==SDL_KEYUP||e.type==SDL_CONTROLLERBUTTONDOWN||e.type==SDL_CONTROLLERBUTTONUP);
    const auto key=e.key.key;
    if(c.rebind){
        if(e.key.repeat)return 1;
        std::lock_guard<std::mutex> lock(c.mutex);
        if(key==SDLK_ESCAPE){c.rebind=false;c.status.clear();}
        else if(reserved_key(key))c.status=L"此按鍵保留給功能快捷鍵";
        else if(e.key.scancode!=SDL_SCANCODE_UNKNOWN){
            psx_keybinds_set_button(1,buttons[c.selected],e.key.scancode);
            psx_keybinds_save();
            c.rebind=false;c.status=L"已儲存按鍵";
        }
        return 1;
    }
    if(key==SDLK_F1||key==SDLK_F6||(key==SDLK_ESCAPE&&c.open)){
        if(e.key.repeat)return 1;
        if(c.open&&key!=SDLK_F6)close_menu(c);
        else if(c.open){
            std::lock_guard<std::mutex> lock(c.mutex);c.tab=2;c.selected=2;
        }else if(psx_host_pause_push("STT2001 settings")){
            {std::lock_guard<std::mutex> lock(c.mutex);load(c);c.open=true;c.status.clear();c.wait_key=0;c.auto_until=0;
                if(key==SDLK_F6){c.tab=2;c.selected=2;}}
            psx_host_set_ui_capture(1);
            psx_host_overlay_set_draw_cb(draw_menu,nullptr);
        }
        return 1;
    }
    if(key==SDLK_F7){
        if(!e.key.repeat){std::lock_guard<std::mutex> lock(c.mutex);toggle_language(c);}
        return 1;
    }
    if(!c.open){
        if(key==SDLK_F5||key==SDLK_F9){
            if(!e.key.repeat){
                const bool saved=request_state(c,key==SDLK_F5);
                host_osd_push(saved?"Save state request queued":"Save state unavailable",1200);
            }
            return 1;
        }
        if(key==SDLK_P){
            if(!e.key.repeat){
                c.wait_key=0;c.auto_until=0;
                if(c.pause_only){c.pause_only=false;psx_host_pause_pop();}
                else c.pause_only=psx_host_pause_push("STT2001 pause")!=0;
            }
            return 1;
        }
        return 0;
    }
    std::unique_lock<std::mutex> lock(c.mutex);
    c.status.clear();
    if(key==SDLK_PAGEUP||key==SDLK_PAGEDOWN){
        c.tab=(c.tab+(key==SDLK_PAGEUP?4:1))%5;c.selected=0;return 1;
    }
    const auto count=menu_rows(c).size();
    if(!count)return 1;
    if(key==SDLK_DOWN)c.selected=(c.selected+1)%count;
    if(key==SDLK_UP)c.selected=(c.selected+count-1)%count;
    const bool enter=key==SDLK_RETURN&&!e.key.repeat;
    const int delta=key==SDLK_LEFT?-1:key==SDLK_RIGHT?1:0;
    if(e.key.repeat||(!enter&&!delta))return 1;
    switch(c.tab){
    case 0:
        if(c.selected==0)toggle_language(c);
        else if(c.selected==1){
            const int size=std::clamp(stt_pc::dialogue_size().load()+(delta?delta:1)*5,80,110);
            if(stt_pc::write_setting(L"DialogueSize",size))stt_pc::dialogue_size().store(size);
            else c.status=L"無法儲存字號";
        }else if(c.auto_read||register_pad()){
            c.auto_read=!c.auto_read;c.wait_key=0;c.auto_until=0;
            if(c.auto_read)c.status=L"只自動翻閱有姓名的單一繁中對話框";
        }else c.status=L"目前無法啟用自動閱讀";
        break;
    case 1:
        if(c.selected==0){
            const int scale=std::clamp(c.resolution+(delta?delta:1),1,4);
            if(stt_pc::write_setting(L"StartupResolution",scale)){
                c.resolution=scale;c.status=L"下次啟動時套用";
            }else c.status=L"無法儲存解析度";
        }else if(c.selected==1){
            PsxHostVideoSettings video{};psx_video_current(&video);video.fullscreen=video.fullscreen?0:1;
            psx_video_apply_live(&video);
        }else{
            const int volume=std::clamp(host_volume_get()+(delta?delta:1)*5,0,100);
            host_volume_set(volume);
            if(!stt_pc::write_setting(L"Volume",volume))c.status=L"音量僅套用於本次遊戲";
        }
        break;
    case 2:
        if(c.selected==0){
            c.speed=std::clamp(c.speed+(delta?delta:1),2,8);
            _putenv_s("PSX_FAST_FORWARD_SPEED",std::to_string(c.speed).c_str());
            if(!stt_pc::write_setting(L"FastForwardSpeed",c.speed))c.status=L"加速倍率僅套用於本次遊戲";
        }else if(c.selected==1&&enter){
            SDL_Event event{};event.type=SDL_KEYDOWN;event.key.key=SDLK_SPACE;event.key.scancode=SDL_SCANCODE_SPACE;
            lock.unlock();close_menu(c);SDL_PushEvent(&event);return 1;
        }else if(c.selected==2||c.selected==3){
            if(delta)c.slot=(c.slot+delta+SAVESTATE_SLOTS)%SAVESTATE_SLOTS;
            else if(request_state(c,c.selected==2)){lock.unlock();close_menu(c);return 1;}
        }else if(c.selected==4){
            if(c.mouse||register_pad()){c.mouse=!c.mouse;c.wheel_until=0;}
            else c.status=L"目前無法啟用滑鼠";
        }
        break;
    case 3:
        if(enter&&c.selected<std::size(buttons))c.rebind=true;
        else if(enter){psx_keybinds_reset_player(1);psx_keybinds_save();c.status=L"已恢復預設按鍵";}
        break;
    default:
        if(enter&&c.cheats[c.selected].supported)c.cheats[c.selected].enabled=!c.cheats[c.selected].enabled;
        break;
    }
    return 1;
}
int apply(CPUState*){
    auto& c=controls();std::lock_guard<std::mutex> lock(c.mutex);if(!c.loaded)return 0;
    stt_cheats::apply(c.cheats,[](uint32_t a,uint16_t& v){uint32_t w=0;if(!psx_peek_word(a&~3u,&w))return false;v=uint16_t(w>>((a&3)*8));return true;},
        [](uint32_t a,uint32_t v,unsigned bytes){if(bytes==4)psx_host_write_word(a,v);else if(bytes==2)psx_host_write_half(a,uint16_t(v));else psx_host_write_byte(a,uint8_t(v));});return 0;
}
struct Register {Register(){psx_host_set_input_sink(input,nullptr);}} registration;
}
extern "C" void stt_pc_controls_frame(){
    auto& c=controls();
    static const bool preferences_applied=[&] {
        host_volume_set(std::clamp(stt_pc::read_setting(L"Volume",host_volume_get()),0,100));
        _putenv_s("PSX_FAST_FORWARD_SPEED",std::to_string(c.speed).c_str());
        return true;
    }();
    (void)preferences_applied;
    apply(nullptr);
    if(!c.auto_read||psx_host_pause_depth()||!SDL_GetKeyboardFocus()){
        c.wait_key=0;c.auto_until=0;return;
    }
    const uint64_t key=stt_pc_dialogue_wait();
    const auto now=SDL_GetTicks();
    if(key!=c.wait_key){c.wait_key=key;c.wait_since=now;c.auto_until=0;}
    if(key&&c.wait_since&&now-c.wait_since>=1600){c.auto_until=now+90;c.wait_since=0;}
}
