"""Exercise the production CineBot tick without game-memory access."""
from pathlib import Path

source = Path('src/net/cinebot.cpp').read_text(encoding='utf-8-sig')
start = source.index('void tick()')
opening = source.index('{', start)
end, depth = opening + 1, 1
while depth:
    depth += (source[end] == '{') - (source[end] == '}')
    end += 1
prefix = r'''
#include <atomic>
#include <cassert>
#include <cstdint>
#include <iostream>
using ULONGLONG=unsigned long long;
constexpr int VK_RBUTTON=2,VK_F4=115,VK_F7=118,VK_F8=119;
bool s2x=true,foreground=true,f=false,rmb=false;
int GetAsyncKeyState(int key){return (key=='F'?f:key==VK_RBUTTON?rmb:false)?0x8000:0;}
ULONGLONG GetTickCount64(){return 100;}
namespace game_runtime {bool is_s2x(){return s2x;}}
std::atomic_bool g_available{true},update_pending{};
std::atomic_int active_count{0};
int spawned=0;
bool game_is_foreground(){return foreground;}
bool key_pressed(int){return false;}
void spawn_at_crosshair(){++spawned;}
void rush_all_toward_player(){}
void move_selected_to_crosshair(){}
void toggle_selected_freeze(){}
void update_on_main_thread(){}
void queue_once(std::atomic_bool&,void(*)(),const char*){}
'''
tests = r'''
int main(){
 tick();rmb=true;f=true;tick();assert(spawned==1);
 for(int i=0;i<100;++i)tick();assert(spawned==1);
 f=false;tick();f=true;tick();assert(spawned==2);
 f=false;tick();rmb=false;f=true;tick();assert(spawned==2);
 rmb=true;tick();assert(spawned==2); // RMB after F is not a new press.
 f=false;tick();foreground=false;f=true;tick();assert(spawned==2);
 foreground=true;tick();assert(spawned==2); // Focus regain with F held is not a press.
 f=false;tick();s2x=false;f=true;tick();assert(spawned==2); // Steam keeps bound Use.
 s2x=true;f=false;tick();g_available=false;f=true;tick();assert(spawned==2);
 std::cout<<"Production S2x CineBot hotkey: hold debounce, re-press, ADS, foreground, Steam and availability gates passed\n";
}
'''
Path('obj').mkdir(exist_ok=True)
Path('obj/test_s2x_hotkey.cpp').write_text(prefix+source[start:end]+tests, encoding='utf-8')
