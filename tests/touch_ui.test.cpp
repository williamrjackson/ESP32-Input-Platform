#include <cassert>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <cstring>
#include <ArduinoJson.h>
#include <lvgl.h>
#include "../src/touch_model.h"
#include "../src/pwm.h"
#include "../src/rgb_model.h"
using String=std::string;
constexpr int MAX_INPUTS=123,MAX_LIGHTS=139;
static uint32_t now=1000;
uint32_t millis(){return now;}
JsonDocument config;
bool paused=false,touchRebuildPending=false,lightOn[MAX_LIGHTS]={};
int8_t pwmForLight[MAX_LIGHTS],rgbForLight[MAX_LIGHTS];
int selectorPosition[MAX_INPUTS];
bool expanded(JsonObject item){return item["source"]=="mcp23017";}
bool boardConnected(int){return true;}
bool rgbItem(JsonObject item){return item["source"]=="ws2812" || item["source"]=="builtinRgb";}
struct RgbOutputs{struct Strip{RgbState state;bool ready=true;}strips[8];}rgbOutputs;
struct Channel{PwmFade fade;bool ready=true,servo=false,enabled=false;double angle=0;int frequency=1000;}pwmChannels[8];
struct Gui{bool enabled(){return true;}}gui;
struct SerialFake{void println(const char*){}}Serial;
std::vector<std::string> emitted;
void touchRecordInput(const String&,const String&);
bool emit(const String &id,const String &action,const String&){if(paused)return false;emitted.push_back(id+":"+action);int n=0;for(JsonObject input:config["inputs"].as<JsonArray>()){if(id==input["id"].as<String>()&&input["type"]=="selector"){for(unsigned p=0;p<input["positions"].size();p++)if(action=="position"+std::to_string(p))selectorPosition[n]=p;}n++;}touchRecordInput(id,action);return true;}
String setRgb(const String&,int,int,int,int,const String&){return "";}
String setLight(const String&,bool on,const String&){lightOn[0]=on;return "";}
String setPwm(const String&,double,double,const String&){return "";}
String setServo(const String&,bool,double,const String&){return "";}
static uint16_t frame[320*480];
namespace TouchBoard{
bool ready=true;
void flush(lv_disp_drv_t *d,const lv_area_t *a,lv_color_t *p){for(int y=a->y1;y<=a->y2;y++)for(int x=a->x1;x<=a->x2;x++)frame[y*320+x]=(p++)->full;lv_disp_flush_ready(d);}
bool begin(){lv_init();static lv_color_t pixels[320*20];static lv_disp_draw_buf_t buffer;lv_disp_draw_buf_init(&buffer,pixels,nullptr,320*20);static lv_disp_drv_t d;lv_disp_drv_init(&d);d.hor_res=320;d.ver_res=480;d.draw_buf=&buffer;d.flush_cb=flush;lv_disp_drv_register(&d);return true;}
}
#define TOUCH_UI_HOST_TEST
#include "../src/touch_ui.h"
void screenshot(const char *path){lv_obj_invalidate(lv_scr_act());lv_refr_now(nullptr);std::ofstream out(path,std::ios::binary);out<<"P6\n320 480\n255\n";for(auto p:frame){char rgb[3]={char(((p>>11)&31)*255/31),char(((p>>5)&63)*255/63),char((p&31)*255/31)};out.write(rgb,3);}}
int main(){
 memset(pwmForLight,-1,sizeof(pwmForLight));memset(rgbForLight,-1,sizeof(rgbForLight));for(auto &p:selectorPosition)p=-1;
 deserializeJson(config,R"({"inputs":[{"id":"Launch","type":"button"},{"id":"Power switch","type":"switch"},{"id":"Volume","type":"encoder"}],"lights":[{"id":"Ready light","mode":"onoff"},{"id":"Fan speed","mode":"pwm"},{"id":"Servo position","mode":"servo"}]})");
 pwmForLight[1]=0;pwmChannels[0].fade.set(65,0,now);pwmChannels[0].frequency=25000;
 pwmForLight[2]=1;pwmChannels[1].servo=true;pwmChannels[1].enabled=true;pwmChannels[1].angle=90;
 touchBegin();screenshot("work/touch-inputs.ppm");
 lv_event_send(touchCards[0].control,LV_EVENT_PRESSED,nullptr);lv_event_send(touchCards[0].control,LV_EVENT_RELEASED,nullptr);
 assert(emitted.size()==2 && emitted[0]=="Launch:press" && emitted[1]=="Launch:release");
 lv_event_send(touchCards[0].control,LV_EVENT_PRESSED,nullptr);lv_event_send(touchCards[0].control,LV_EVENT_PRESS_LOST,nullptr);assert(emitted.back()=="Launch:release");
 paused=true;size_t before=emitted.size();lv_event_send(touchCards[0].control,LV_EVENT_PRESSED,nullptr);assert(emitted.size()==before);paused=false;
 lv_obj_add_state(touchCards[1].control,LV_STATE_CHECKED);lv_event_send(touchCards[1].control,LV_EVENT_VALUE_CHANGED,nullptr);assert(emitted.back()=="Power switch:press");
 touchDetents[2].step(-1);now+=10;touchLoop();assert(emitted.back()=="Volume:ccw");
 touchDetents[2].move(53);now+=10;touchLoop();assert(touchEncoderPosition[2]==2);
 touchFeedback("");lightOn[0]=true;touchPage=1;touchBuildPage();touchRefresh();screenshot("work/touch-outputs.ppm");
 assert(lv_obj_get_style_bg_color(touchCards[0].indicator,LV_PART_MAIN).full==touchAccent().full);
 assert(std::string(lv_label_get_text(touchCards[1].value)).find("65.0%")!=std::string::npos);
 assert(std::string(lv_label_get_text(touchCards[2].value)).find("90 degrees")!=std::string::npos);
 lightOn[0]=false;touchRefresh();assert(lv_obj_get_style_bg_color(touchCards[0].indicator,LV_PART_MAIN).full==lv_color_hex(0x455165).full);
 config["inputs"].clear();config["lights"].clear();touchRebuildPending=true;now+=10;touchLoop();assert(touchPage==0 && touchCards[0].index==-1);
 for(int i=0;i<123;i++){auto item=config["inputs"].add<JsonObject>();item["id"]="b"+std::to_string(i);item["type"]="button";}
 for(int i=0;i<139;i++){auto item=config["lights"].add<JsonObject>();item["id"]="o"+std::to_string(i);}
 touchPage=87;touchBuildPage();touchRefresh();assert(touchPage==touchLayout.pages-1);bool lastSeen=false;for(auto &card:touchCards)if(card.output&&card.index==138)lastSeen=true;assert(lastSeen);
 config["inputs"].clear();config["lights"].clear();
 deserializeJson(config,R"({"inputs":[{"id":"mode","type":"selector","positions":[{"label":"Left"},{"label":"Center"},{"label":"Right"}]}],"lights":[{"id":"boardLed","source":"builtinRgb","mode":"rgb"}]})");
 rgbForLight[0]=0;rgbOutputs.strips[0].state.begin(1,0xFF0000,25);rgbOutputs.strips[0].state.setOn(true);
 touchPage=0;touchBuildPage();touchRefresh();lv_dropdown_set_selected(touchCards[0].control,2);lv_event_send(touchCards[0].control,LV_EVENT_VALUE_CHANGED,nullptr);
 assert(emitted.back()=="mode:position2"&&selectorPosition[0]==2);touchRefresh();
 assert(std::string(lv_label_get_text(touchCards[0].value))=="Right");
 assert(std::string(lv_label_get_text(touchCards[1].value)).find("RGB")!=std::string::npos);
 config["name"]="Train Symphony";touchRebuildPending=true;now+=10;touchLoop();assert(std::string(lv_label_get_text(touchTitle))=="Train Symphony");
 config["name"]="";touchRebuildPending=true;now+=10;touchLoop();assert(std::string(lv_label_get_text(touchTitle))=="Input Studio");
 config.remove("name");touchRebuildPending=true;now+=10;touchLoop();assert(std::string(lv_label_get_text(touchTitle))=="Input Studio");
 config.clear();config["name"]="Button controls";
 for(int i=0;i<4;i++){auto item=config["inputs"].add<JsonObject>();item["id"]="Button-"+std::to_string(i+1);item["type"]="button";}
 touchPage=0;touchBuildPage();touchRefresh();lv_obj_update_layout(lv_scr_act());
 assert(touchLayout.pages==1&&touchCards[0].square);
 assert(lv_obj_get_width(touchCards[0].control)==lv_obj_get_height(touchCards[0].control));
 assert(lv_obj_get_y(touchCards[0].control)==lv_obj_get_y(touchCards[1].control));
 assert(lv_obj_get_y(touchCards[2].control)>lv_obj_get_y(touchCards[0].control));
 assert(std::string(lv_label_get_text(touchCards[0].title))=="Button-1");
 assert(lv_obj_has_flag(touchNext,LV_OBJ_FLAG_HIDDEN));screenshot("work/touch-four-buttons.ppm");
 for(int i=0;i<4;i++){auto item=config["inputs"].add<JsonObject>();item["id"]="Switch-"+std::to_string(i+1);item["type"]="switch";}
 touchBuildPage();touchRefresh();lv_obj_update_layout(lv_scr_act());assert(touchLayout.pages==1);
 for(int i=1;i<4;i++)assert(lv_obj_get_y(touchCards[i].control)==lv_obj_get_y(touchCards[0].control));
 screenshot("work/touch-mixed-buttons.ppm");
 size_t eventsBefore=emitted.size();lv_event_send(touchCards[0].control,LV_EVENT_PRESSED,nullptr);lv_event_send(touchCards[0].control,LV_EVENT_RELEASED,nullptr);
 assert(emitted.size()==eventsBefore+2&&emitted[eventsBefore]=="Button-1:press"&&emitted.back()=="Button-1:release");
 config["inputs"][0]["touchLatch"]=true;config["inputs"][1]["touchLatch"]=true;touchBuildPage();
 lv_event_send(touchCards[0].control,LV_EVENT_CLICKED,nullptr);lv_event_send(touchCards[1].control,LV_EVENT_CLICKED,nullptr);
 assert(touchInputOn[0]&&touchInputOn[1]);
 lv_event_send(touchCards[0].control,LV_EVENT_RELEASED,nullptr);assert(touchInputOn[0]&&touchInputOn[1]);
 lv_event_send(touchCards[0].control,LV_EVENT_CLICKED,nullptr);assert(!touchInputOn[0]&&touchInputOn[1]);
 config.clear();config["name"]="Train Symphony";config["serialProtocol"]="bitmask16";
 memset(touchInputOn,0,sizeof(touchInputOn));memset(pwmForLight,-1,sizeof(pwmForLight));memset(rgbForLight,-1,sizeof(rgbForLight));
 for(int i=0;i<16;i++){
  auto b=config["inputs"].add<JsonObject>();b["id"]="button"+std::to_string(i+1);b["type"]="button";b["source"]="virtual";b["touchLatch"]=true;
  auto o=config["lights"].add<JsonObject>();o["id"]="led"+std::to_string(i+1);o["source"]="virtual";o["mode"]="onoff";
 }
 touchPage=0;touchBuildPage();touchRefresh();lv_obj_update_layout(lv_scr_act());
 assert(touchLayout.pages==4);
 for(int i=0;i<16;i++){assert(touchCards[i].square&&touchCards[i].index==i);assert(lv_obj_get_width(touchCards[i].control)==68);assert(lv_obj_get_y(touchCards[i].control)==17+(i/4)*76);}
 assert(touchCards[16].index==-1);screenshot("work/touch-train-symphony.ppm");
 lv_event_send(touchCards[0].control,LV_EVENT_CLICKED,nullptr);lv_event_send(touchCards[15].control,LV_EVENT_CLICKED,nullptr);assert(touchInputOn[0]&&touchInputOn[15]);
 lv_event_send(touchNext,LV_EVENT_CLICKED,nullptr);assert(touchCards[0].output&&touchInputOn[0]&&touchInputOn[15]);
 for(int i=0;i<16;i++)config["lights"][i]["buttonId"]=config["inputs"][i]["id"];
 touchPage=0;touchBuildPage();touchRefresh();lv_obj_update_layout(lv_scr_act());
 assert(touchLayout.pages==1&&lv_obj_has_flag(touchNext,LV_OBJ_FLAG_HIDDEN));
 for(int i=0;i<16;i++){assert(touchCards[i].backlight==i&&touchCards[i].indicator);assert(touchCards[i].index==i&&!touchCards[i].output);}
 lightOn[0]=true;lightOn[15]=true;touchRefresh();
 assert(lv_obj_get_style_bg_color(touchCards[0].indicator,0).full==lv_color_hex(0xffd166).full);
 assert(lv_obj_get_style_bg_color(touchCards[1].indicator,0).full==lv_color_hex(0x455165).full);
 assert(lv_obj_get_style_bg_color(touchCards[15].indicator,0).full==lv_color_hex(0xffd166).full);
 screenshot("work/touch-button-backlights.ppm");
 lightOn[0]=false;touchRefresh();assert(lv_obj_get_style_bg_color(touchCards[0].indicator,0).full==lv_color_hex(0x455165).full);
 // A standalone output after linked ones must keep its original serial index.
 config["lights"][7].remove("buttonId");touchBuildPage();bool standalone=false;
 for(int page=0;page<touchLayout.pages;page++){touchPage=page;touchBuildPage();for(auto &card:touchCards)if(card.output){assert(card.index==7);standalone=true;}}
 assert(standalone);
 std::cout<<"PASS: real LVGL widgets, press/release/cancel, pause, switch, detents, output status, pages and config rebuild\n";
}
