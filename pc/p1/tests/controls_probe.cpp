#include "../pc_controls.cpp"
#include <tuple>
int paused=0,captured=0;PsxHostInputSinkFn sink=nullptr;PsxHostOverlayDrawFn drawer=nullptr;
std::vector<std::tuple<uint32_t,uint32_t,unsigned>> writes;
int volume=100,saved_slot=-1;
SDL_Scancode rebound=SDL_SCANCODE_UNKNOWN;
uint64_t ticks=100,dialogue_wait=0;
bool focused=false;
extern "C" {
int psx_host_pause_push(const char*){++paused;return 1;}void psx_host_pause_pop(){--paused;}
int psx_host_pause_depth(){return paused;}
void psx_host_set_ui_capture(int on){captured=on;}
int psx_host_ui_capture_active(){return captured;}
void psx_host_set_input_sink(PsxHostInputSinkFn fn,void*){sink=fn;}
void psx_host_overlay_set_draw_cb(PsxHostOverlayDrawFn fn,void*){drawer=fn;}
int psx_presentation_fast_forward(){return 0;}
uint64_t stt_pc_dialogue_wait(){return dialogue_wait;}
void host_osd_push(const char*,int){}
void psx_video_current(PsxHostVideoSettings* v){*v={};}
unsigned psx_video_apply_live(const PsxHostVideoSettings*){return 0;}
int host_volume_get(){return volume;}
void host_volume_set(int value){volume=value;}
int savestate_slot_exists(int){return 0;}
int savestate_request_save(int slot){saved_slot=slot;return 1;}
int savestate_request_load(int){return 0;}
int psx_mod_set_pad_transform(uint32_t player,const PSXModPadTransform*){return player==0;}
SDL_Scancode psx_keybinds_get_button(int,int){return rebound;}
void psx_keybinds_set_button(int,int,SDL_Scancode code){rebound=code;}
void psx_keybinds_reset_player(int){rebound=SDL_SCANCODE_UNKNOWN;}
void psx_keybinds_save(){}
SDL_Window* SDL_GetKeyboardFocus(){return focused?reinterpret_cast<SDL_Window*>(1):nullptr;}
SDL_MouseButtonFlags SDL_GetMouseState(float*,float*){return 0;}
Uint64 SDL_GetTicks(){return ticks;}
bool SDL_PushEvent(SDL_Event*){return true;}
const char* SDL_GetScancodeName(SDL_Scancode){return "S";}
int psx_peek_word(uint32_t,uint32_t* v){*v=0;return 1;}
void psx_host_write_word(uint32_t a,uint32_t v){writes.emplace_back(a,v,4);}
void psx_host_write_half(uint32_t a,uint16_t v){writes.emplace_back(a,v,2);}
void psx_host_write_byte(uint32_t a,uint8_t v){writes.emplace_back(a,v,1);}
}
int main(){
    if(!sink)return 1;SDL_Event e{};e.type=SDL_KEYDOWN;e.key.key=SDLK_SPACE;
    if(sink(&e,nullptr)!=0)return 2; // Native TurboToggle must receive Space.
    e.key.key=SDLK_F1;if(!sink(&e,nullptr)||paused!=1||!captured||!drawer)return 3;
    auto& c=controls();size_t supported=0;for(auto& a:c.cheats){if(a.enabled)return 4;supported+=a.supported;}
    if(c.cheats.size()!=9||supported!=6)return 5;
    HWND window=CreateWindowW(L"STATIC",L"Menu probe",WS_POPUP,0,0,800,620,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);HDC dc=GetDC(window);
    PIXELFORMATDESCRIPTOR fmt{};fmt.nSize=sizeof(fmt);fmt.nVersion=1;fmt.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL;fmt.iPixelType=PFD_TYPE_RGBA;fmt.cColorBits=32;
    if(!SetPixelFormat(dc,ChoosePixelFormat(dc,&fmt),&fmt))return 16;
    HGLRC bootstrap=wglCreateContext(dc);wglMakeCurrent(dc,bootstrap);
    using CreateContext=HGLRC(WINAPI*)(HDC,HGLRC,const int*);auto createContext=(CreateContext)wglGetProcAddress("wglCreateContextAttribsARB");
    const int attrs[]={0x2091,3,0x2092,3,0x9126,1,0};if(!createContext)return 17;
    HGLRC context=createContext(dc,nullptr,attrs);if(!context||!wglMakeCurrent(dc,context))return 18;wglDeleteContext(bootstrap);
    glViewport(0,0,800,620);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);drawer(800,620,nullptr);glFinish();
    std::vector<unsigned char> pixels(800*620*4);glReadPixels(0,0,800,620,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());unsigned yellow=0,white=0;
    for(size_t i=0;i<pixels.size();i+=4){if(pixels[i]>220&&pixels[i+1]>190&&pixels[i+2]<130)++yellow;if(pixels[i]>200&&pixels[i+1]>200&&pixels[i+2]>200)++white;std::swap(pixels[i],pixels[i+2]);}
    if(yellow<100||white<1000||glGetError()!=GL_NO_ERROR)return 19;
    BITMAPFILEHEADER file{};file.bfType=0x4d42;file.bfOffBits=sizeof(file)+sizeof(BITMAPINFOHEADER);file.bfSize=file.bfOffBits+pixels.size();
    BITMAPINFOHEADER info{};info.biSize=sizeof(info);info.biWidth=800;info.biHeight=620;info.biPlanes=1;info.biBitCount=32;
    std::ofstream bmp("work/p0/controls-menu.bmp",std::ios::binary);bmp.write((char*)&file,sizeof(file));bmp.write((char*)&info,sizeof(info));bmp.write((char*)pixels.data(),pixels.size());bmp.close();
    wglMakeCurrent(nullptr,nullptr);wglDeleteContext(context);ReleaseDC(window,dc);DestroyWindow(window);
    std::printf("menu core rendering: highlighted pixels=%u text pixels=%u GL_error=0\n",yellow,white);
    const bool chinese=stt_pc::chinese_dialogue();
    e.key.key=SDLK_F7;sink(&e,nullptr);if(stt_pc::chinese_dialogue()==chinese)return 20;
    sink(&e,nullptr);if(stt_pc::chinese_dialogue()!=chinese)return 21;
    e.key.key=SDLK_PAGEDOWN;sink(&e,nullptr);sink(&e,nullptr);
    if(c.tab!=2)return 22;
    c.selected=2;e.key.key=SDLK_RIGHT;sink(&e,nullptr);
    e.key.key=SDLK_RETURN;sink(&e,nullptr);
    if(saved_slot!=1||c.open||paused||captured)return 23;
    e.key.key=SDLK_F1;sink(&e,nullptr);
    e.key.key=SDLK_PAGEDOWN;sink(&e,nullptr);
    e.key.key=SDLK_RETURN;sink(&e,nullptr);
    e.key.key=SDLK_D;e.key.scancode=SDL_SCANCODE_D;sink(&e,nullptr);
    if(c.rebind||rebound!=SDL_SCANCODE_D)return 24;
    e.key.key=SDLK_PAGEDOWN;sink(&e,nullptr);if(c.tab!=4)return 25;
    stt_pc_controls_frame();if(!writes.empty())return 6;
    e.key.key=SDLK_F1;
    e.key.repeat=true;sink(&e,nullptr);if(!c.open||paused!=1)return 7;e.key.repeat=false;
    e.key.key=SDLK_RETURN;sink(&e,nullptr);stt_pc_controls_frame();if(writes.size()!=3)return 8;
    for(auto [a,v,n]:writes)if(a<0x800bd800||a>=0x80200000||n!=2||v!=999)return 9;
    sink(&e,nullptr);writes.clear();stt_pc_controls_frame();if(!writes.empty())return 10;
    e.key.key=SDLK_ESCAPE;sink(&e,nullptr);if(c.open||paused||captured||drawer)return 11;
    e.key.key=SDLK_SPACE;if(sink(&e,nullptr)!=0)return 12;
    focused=true;c.auto_read=true;dialogue_wait=1;
    stt_pc_controls_frame();ticks+=1600;stt_pc_controls_frame();
    PSXModPadOutput pad{};pad.buttons=0xffff;
    if(!pad_transform(nullptr,&pad)||(pad.buttons&0x2000))return 26;
    ticks+=100;stt_pc_controls_frame();pad.buttons=0xffff;
    if(pad_transform(nullptr,&pad))return 27;
    c.auto_read=false;c.mouse=true;
    SDL_Event wheel{};wheel.type=SDL_EVENT_MOUSE_WHEEL;wheel.wheel.y=1;
    if(!sink(&wheel,nullptr)||!pad_transform(nullptr,&pad)||(pad.buttons&0x10))return 28;
    SDL_Event blur{};blur.type=SDL_EVENT_WINDOW_FOCUS_LOST;sink(&blur,nullptr);
    pad.buttons=0xffff;if(pad_transform(nullptr,&pad))return 29;
    std::istringstream bad("[patch]\n800556D6 1400\n[unaligned]\n9013022D 1\n[conditional]\nD013022C 0001\n80130326 0009\n");
    auto codes=stt_cheats::parse(bad);if(codes[0].supported||codes[1].supported||!codes[2].supported)return 13;
    codes[2].enabled=true;unsigned count=0;
    stt_cheats::apply(codes,[](uint32_t,uint16_t& v){v=0;return true;},[&](uint32_t,uint32_t,unsigned){++count;});if(count)return 14;
    stt_cheats::apply(codes,[](uint32_t,uint16_t& v){v=1;return true;},[&](uint32_t,uint32_t,unsigned){++count;});if(count!=1)return 15;
    std::puts("controls_probe: menu rendering, language toggle, save slot, keyboard rebind, pause/capture and cheat controls passed");return 0;
}
