#pragma once
#ifndef TOUCH_UI_HOST_TEST
#include "touch_board.h"
#endif
#include <limits.h>
#include "config_name.h"
#include "touch_layout.h"

// Created only for the visible page, keeping memory bounded with 262 mappings.
static constexpr int TOUCH_PAGE_SIZE=TouchLayout::VISIBLE;
static TouchLayout touchLayout;
struct TouchCard {int index=-1,backlight=-1;bool output=false,pressed=false,square=false;lv_obj_t *title=nullptr,*value=nullptr,*indicator=nullptr,*control=nullptr,*aux=nullptr;};
static TouchCard touchCards[TOUCH_PAGE_SIZE];
static bool touchInputOn[MAX_INPUTS]={},touchReleasePending[MAX_INPUTS]={};
static int32_t touchEncoderPosition[MAX_INPUTS]={};
static TouchDetents touchDetents[MAX_INPUTS];
static lv_obj_t *touchTitle,*touchContent,*touchPageLabel,*touchStatus,*touchNotice,*touchPrevious,*touchNext;
static int touchPage=0;
static uint32_t touchLastFrame=0,touchLastRefresh=0;
static lv_color_t touchAccent(){return lv_color_hex(0x64e5bb);}
static lv_obj_t *touchLabel(lv_obj_t *parent,const char *text,int x,int y,int width=0){
  auto *label=lv_label_create(parent);lv_label_set_text(label,text);lv_obj_set_pos(label,x,y);
  if(width){lv_obj_set_width(label,width);lv_label_set_long_mode(label,LV_LABEL_LONG_DOT);}return label;
}
static lv_obj_t *touchButton(lv_obj_t *parent,const char *text,int x,int y,int width){
  auto *button=lv_btn_create(parent);lv_obj_set_pos(button,x,y);lv_obj_set_size(button,width,36);
  lv_obj_set_style_radius(button,10,0);lv_obj_set_style_bg_color(button,lv_color_hex(0x2d4259),0);
  auto *label=lv_label_create(button);lv_label_set_text(label,text);lv_obj_center(label);return button;
}
static void touchFeedback(const String &error){lv_label_set_text(touchNotice,error.c_str());}
void touchRecordInput(const String &id,const String &action){
  int index=0;for(JsonObject input:config["inputs"].as<JsonArray>()){
    if(id==input["id"].as<String>()){
      if(action=="press" || action=="release")touchInputOn[index]=action=="press";
      if(action=="cw" && touchEncoderPosition[index]<INT32_MAX)touchEncoderPosition[index]++;
      if(action=="ccw" && touchEncoderPosition[index]>INT32_MIN)touchEncoderPosition[index]--;
      return;
    }index++;
  }
}
static String mappingPositionAction(int position){char text[12];snprintf(text,sizeof(text),"%d",position);return String(text);}
static JsonObject touchMapping(const TouchCard &card){return config[card.output?"lights":"inputs"][card.index].as<JsonObject>();}
static void touchInputEvent(lv_event_t *event){
  auto &card=*(TouchCard*)lv_event_get_user_data(event);JsonObject input=touchMapping(card);
  lv_event_code_t code=lv_event_get_code(event);String id=input["id"].as<String>();
  if(input["type"]=="button" && (input["touchLatch"] | false)){
    if(code==LV_EVENT_CLICKED && !emit(id,touchInputOn[card.index]?"release":"press","touch"))touchFeedback("Input paused or message queue busy");
  }else if(input["type"]=="button"){
    if(code==LV_EVENT_PRESSED){
      if(touchReleasePending[card.index]){
        if(!emit(id,"release","touch")){touchFeedback("Waiting to release previous press");return;}
        touchReleasePending[card.index]=false;
      }
      card.pressed=emit(id,"press","touch");if(!card.pressed)touchFeedback("Input paused or message queue busy");}
    if((code==LV_EVENT_RELEASED || code==LV_EVENT_PRESS_LOST) && card.pressed){card.pressed=false;if(!emit(id,"release","touch")){touchReleasePending[card.index]=true;touchFeedback("Release waiting for message queue");}}
  }else if(input["type"]=="selector" && code==LV_EVENT_VALUE_CHANGED){
    int position=lv_dropdown_get_selected(card.control);
    if(!emit(id,String("position")+mappingPositionAction(position),"touch")){if(selectorPosition[card.index]>=0)lv_dropdown_set_selected(card.control,selectorPosition[card.index]);touchFeedback("Selector paused or message queue busy");}
  }else if(input["type"]=="switch" && code==LV_EVENT_VALUE_CHANGED){
    bool on=lv_obj_has_state(card.control,LV_STATE_CHECKED);
    if(!emit(id,on?"press":"release","touch")){
      if(on)lv_obj_clear_state(card.control,LV_STATE_CHECKED);else lv_obj_add_state(card.control,LV_STATE_CHECKED);
      touchFeedback("Input paused or message queue busy");
    }
  }else if(input["type"]=="encoder"){
    if(code==LV_EVENT_VALUE_CHANGED)touchDetents[card.index].move(lv_slider_get_value(card.control));
    if(code==LV_EVENT_RELEASED || code==LV_EVENT_PRESS_LOST){touchDetents[card.index].center();lv_slider_set_value(card.control,50,LV_ANIM_OFF);}
  }
}
struct TouchStep {TouchCard *card;int direction;};
static TouchStep touchSteps[TOUCH_PAGE_SIZE*2];
static void touchStepEvent(lv_event_t *event){auto &step=*(TouchStep*)lv_event_get_user_data(event);touchDetents[step.card->index].step(step.direction);}
static void touchRgbColorEvent(lv_event_t *event){
  auto &card=*(TouchCard*)lv_event_get_user_data(event);auto &state=rgbOutputs.strips[rgbForLight[card.index]].state;
  const uint32_t colors[]={0x64E5BB,0xFF4040,0x40FF40,0x4080FF,0xFFB040,0xFFFFFF};
  uint32_t current=state.pixels.empty()?0:state.pixels[0];int selected=0;
  for(int i=0;i<6;i++)if(colors[i]==current){selected=(i+1)%6;break;}uint32_t color=colors[selected];
  touchFeedback(setRgb(touchMapping(card)["id"].as<String>(),(color>>16)&255,(color>>8)&255,color&255,state.brightness>0?state.brightness:25,"touch"));
}
static void touchOutputEvent(lv_event_t *event){
  auto &card=*(TouchCard*)lv_event_get_user_data(event);JsonObject output=touchMapping(card);String id=output["id"].as<String>();
  if(rgbItem(output)){
    auto &state=rgbOutputs.strips[rgbForLight[card.index]].state;uint32_t color=state.pixels.empty()?0:state.pixels[0];
    touchFeedback(setRgb(id,(color>>16)&255,(color>>8)&255,color&255,lv_slider_get_value(card.control),"touch"));
  }
  else if(output["mode"]=="pwm")touchFeedback(setPwm(id,lv_slider_get_value(card.control),0,"touch"));
  else if(output["mode"]=="servo"){
    bool enabled=lv_event_get_target(event)==card.control;
    touchFeedback(setServo(id,enabled,enabled?lv_slider_get_value(card.control):0,"touch"));
  }else touchFeedback(setLight(id,!lightOn[card.index],"touch"));
}
static int touchVisibleOutputs[MAX_LIGHTS],touchBacklights[MAX_INPUTS];
static int touchCount(){
  for(auto &index:touchBacklights)index=-1;
  int visible=0,outputIndex=0;
  for(JsonObject output:config["lights"].as<JsonArray>()){
    int button=-1,index=0;String id=output["buttonId"] | "";
    if(id.length())for(JsonObject input:config["inputs"].as<JsonArray>()){
      if(input["id"].as<String>()==id && input["type"]=="button"){button=index;break;}index++;
    }
    if(button>=0)touchBacklights[button]=outputIndex;else touchVisibleOutputs[visible++]=outputIndex;
    outputIndex++;
  }
  return config["inputs"].size()+visible;
}
static void touchBuildPage();
static void touchPageEvent(lv_event_t *event){
  // Release a held momentary control before deleting its event target.
  for(auto &card:touchCards)if(card.pressed){
    JsonObject input=touchMapping(card);if(!emit(input["id"].as<String>(),"release","touch"))touchReleasePending[card.index]=true;card.pressed=false;
  }

  for(auto &state:touchDetents)state.pending=0;
  touchPage+=(intptr_t)lv_event_get_user_data(event);touchBuildPage();
}
static void touchBuildPage(){
  if(touchTitle)lv_label_set_text(touchTitle,configurationName(config));
  lv_obj_clean(touchContent);int count=touchCount(),inputs=config["inputs"].size();
  for(int i=0;i<count;i++)touchLayout.items[i].button=i<inputs && config["inputs"][i]["type"]=="button";
  int screenWidth=lv_disp_get_hor_res(nullptr),screenHeight=lv_disp_get_ver_res(nullptr);
  touchLayout.build(count,screenWidth-24,screenHeight-106);
  if(touchLayout.pages>1)touchLayout.build(count,screenWidth-24,screenHeight-150);
  int pages=touchLayout.pages;
  lv_obj_set_height(touchContent,touchLayout.height);lv_obj_set_y(touchNotice,pages==1?screenHeight-20:screenHeight-70);
  for(auto *nav:{touchPrevious,touchNext,touchPageLabel}){if(pages==1)lv_obj_add_flag(nav,LV_OBJ_FLAG_HIDDEN);else lv_obj_clear_flag(nav,LV_OBJ_FLAG_HIDDEN);}
  if(touchPage>=pages)touchPage=pages-1;if(touchPage<0)touchPage=0;
  lv_label_set_text_fmt(touchPageLabel,"%d / %d",touchPage+1,pages);
  if(touchPage==0)lv_obj_add_state(touchPrevious,LV_STATE_DISABLED);else lv_obj_clear_state(touchPrevious,LV_STATE_DISABLED);
  if(touchPage==pages-1)lv_obj_add_state(touchNext,LV_STATE_DISABLED);else lv_obj_clear_state(touchNext,LV_STATE_DISABLED);
  for(auto &card:touchCards)card=TouchCard{};
  int slot=0;
  for(int absolute=0;absolute<count;absolute++){
    const auto &rect=touchLayout.items[absolute];if(rect.page!=touchPage)continue;
    auto &card=touchCards[slot++];
    card.output=absolute>=inputs;card.index=card.output?touchVisibleOutputs[absolute-inputs]:absolute;JsonObject mapping=touchMapping(card);
    if(rect.button){
      card.square=true;card.control=touchButton(touchContent,mapping["id"] | "",rect.x,rect.y,rect.width);
      lv_obj_set_height(card.control,rect.height);lv_obj_set_style_radius(card.control,12,0);
      lv_obj_set_style_bg_color(card.control,lv_color_hex(0x244b50),0);
      lv_obj_set_style_bg_color(card.control,touchAccent(),LV_STATE_PRESSED);
      lv_obj_set_style_text_color(card.control,lv_color_hex(0x10151e),LV_STATE_PRESSED);
      lv_obj_set_style_pad_all(card.control,6,0);card.title=lv_obj_get_child(card.control,0);
      lv_obj_set_width(card.title,rect.width-12);lv_obj_set_style_max_height(card.title,rect.height-12,0);lv_label_set_long_mode(card.title,LV_LABEL_LONG_WRAP);
      lv_obj_set_style_text_align(card.title,LV_TEXT_ALIGN_CENTER,0);
      lv_obj_set_style_text_font(card.title,rect.width>=100?&lv_font_montserrat_20:&lv_font_montserrat_14,0);lv_obj_center(card.title);
      card.backlight=touchBacklights[card.index];
      if(card.backlight>=0){
        card.indicator=lv_obj_create(card.control);lv_obj_set_size(card.indicator,10,10);lv_obj_align(card.indicator,LV_ALIGN_TOP_RIGHT,0,0);
        lv_obj_set_style_radius(card.indicator,LV_RADIUS_CIRCLE,0);lv_obj_set_style_border_width(card.indicator,1,0);lv_obj_set_style_border_color(card.indicator,lv_color_hex(0x99a9be),0);
        lv_obj_clear_flag(card.indicator,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
      }
      lv_obj_add_event_cb(card.control,touchInputEvent,LV_EVENT_ALL,&card);continue;
    }
    auto *box=lv_obj_create(touchContent);lv_obj_set_size(box,rect.width,rect.height);lv_obj_set_pos(box,rect.x,rect.y);
    lv_obj_clear_flag(box,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_style_radius(box,16,0);lv_obj_set_style_border_width(box,1,0);
    lv_obj_set_style_border_color(box,lv_color_hex(0x344052),0);lv_obj_set_style_bg_color(box,lv_color_hex(0x192230),0);lv_obj_set_style_pad_all(box,8,0);
    card.title=touchLabel(box,mapping["id"] | "",0,0,128);lv_obj_set_style_text_font(card.title,&lv_font_montserrat_14,0);lv_obj_set_width(card.title,card.output?104:128);lv_label_set_long_mode(card.title,LV_LABEL_LONG_DOT);
    card.value=touchLabel(box,"",0,22,128);lv_label_set_long_mode(card.value,LV_LABEL_LONG_DOT);lv_obj_set_height(card.value,17);lv_obj_set_style_text_font(card.value,&lv_font_montserrat_14,0);lv_obj_set_style_text_color(card.value,lv_color_hex(0x99a9be),0);
    if(!card.output){
      if(mapping["type"]=="encoder"){
        auto *minus=touchButton(box,"-",0,40,32);auto *plus=touchButton(box,"+",96,40,32);
        for(auto *button:{minus,plus}){lv_obj_set_height(button,28);lv_obj_set_style_pad_all(button,0,0);lv_obj_set_style_radius(button,8,0);}
        touchSteps[(slot-1)*2]={&card,-1};touchSteps[(slot-1)*2+1]={&card,1};
        lv_obj_add_event_cb(minus,touchStepEvent,LV_EVENT_CLICKED,&touchSteps[(slot-1)*2]);lv_obj_add_event_cb(plus,touchStepEvent,LV_EVENT_CLICKED,&touchSteps[(slot-1)*2+1]);
        card.control=lv_slider_create(box);lv_obj_set_pos(card.control,14,78);lv_obj_set_size(card.control,100,8);lv_slider_set_range(card.control,0,100);lv_slider_set_value(card.control,50,LV_ANIM_OFF);
      }else if(mapping["type"]=="selector"){
        card.control=lv_dropdown_create(box);lv_obj_set_pos(card.control,0,44);lv_obj_set_size(card.control,128,36);String options;
        for(JsonObject position:mapping["positions"].as<JsonArray>()){if(options.length())options+="\n";options+=position["label"].as<String>();}
        lv_dropdown_set_options(card.control,options.c_str());if(selectorPosition[card.index]>=0)lv_dropdown_set_selected(card.control,selectorPosition[card.index]);
      }else if(mapping["type"]=="switch"){
        card.control=lv_switch_create(box);lv_obj_set_pos(card.control,28,44);lv_obj_set_size(card.control,72,36);
        if(touchInputOn[card.index])lv_obj_add_state(card.control,LV_STATE_CHECKED);
      }else card.control=touchButton(box,"Hold to press",0,44,260);
      lv_obj_add_event_cb(card.control,touchInputEvent,LV_EVENT_ALL,&card);
    }else{
      card.indicator=lv_obj_create(box);lv_obj_set_pos(card.indicator,108,0);lv_obj_set_size(card.indicator,16,16);
      lv_obj_set_style_radius(card.indicator,LV_RADIUS_CIRCLE,0);lv_obj_set_style_border_width(card.indicator,0,0);lv_obj_clear_flag(card.indicator,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
      if(rgbItem(mapping)){
        card.control=lv_slider_create(box);lv_obj_set_pos(card.control,10,60);lv_obj_set_size(card.control,50,10);lv_slider_set_range(card.control,0,100);
        lv_obj_add_event_cb(card.control,touchOutputEvent,LV_EVENT_RELEASED,&card);
        card.aux=touchButton(box,"Color",72,44,56);lv_obj_add_event_cb(card.aux,touchRgbColorEvent,LV_EVENT_CLICKED,&card);
      }else if(mapping["mode"]=="pwm" || mapping["mode"]=="servo"){
        card.control=lv_slider_create(box);lv_obj_set_pos(card.control,10,60);lv_obj_set_size(card.control,mapping["mode"]=="servo"?50:108,10);
        lv_slider_set_range(card.control,0,mapping["mode"]=="servo"?180:100);
        lv_obj_add_event_cb(card.control,touchOutputEvent,LV_EVENT_RELEASED,&card);
        if(mapping["mode"]=="servo"){card.aux=touchButton(box,"Disable",72,44,56);lv_obj_add_event_cb(card.aux,touchOutputEvent,LV_EVENT_CLICKED,&card);}
      }else {card.control=touchButton(box,"Toggle",0,44,128);lv_obj_add_event_cb(card.control,touchOutputEvent,LV_EVENT_CLICKED,&card);}
    }
  }
  if(!count)touchLabel(touchContent,"No controls configured.\nConnect to Input Studio Wi-Fi\nto import or create a configuration.",12,70,270);
}
static void touchRefresh(){
  lv_label_set_text(touchStatus,paused?"PAUSED  /  inputs paused":gui.enabled()?"LIVE  /  Wi-Fi setup available":"LIVE  /  Wi-Fi disabled");
  for(auto &card:touchCards){if(card.index<0)continue;JsonObject mapping=touchMapping(card);
    if(!card.output){
      if(card.backlight>=0){
        JsonObject output=config["lights"][card.backlight];bool available=!expanded(output)||boardConnected(output["address"].as<int>()-32);
        lv_color_t color=available&&lightOn[card.backlight]?lv_color_hex(0xffd166):lv_color_hex(0x455165);
        if(lv_obj_get_style_bg_color(card.indicator,0).full!=color.full)lv_obj_set_style_bg_color(card.indicator,color,0);
      }
      if(card.square){
        lv_color_t bg=touchInputOn[card.index]?touchAccent():lv_color_hex(0x244b50),text=touchInputOn[card.index]?lv_color_hex(0x10151e):lv_color_hex(0xe6edf5);
        if(lv_obj_get_style_bg_color(card.control,0).full!=bg.full)lv_obj_set_style_bg_color(card.control,bg,0);
        if(lv_obj_get_style_text_color(card.control,0).full!=text.full)lv_obj_set_style_text_color(card.control,text,0);continue;
      }
      if(mapping["type"]=="encoder")lv_label_set_text_fmt(card.value,"%ld detents",(long)touchEncoderPosition[card.index]);
      else if(mapping["type"]=="selector"){
        int position=selectorPosition[card.index];lv_label_set_text(card.value,position>=0?(mapping["positions"][position]["label"] | ""):("Select a position"));
        if(position>=0 && !lv_obj_has_state(card.control,LV_STATE_PRESSED))lv_dropdown_set_selected(card.control,position);
      }
      else {lv_label_set_text(card.value,touchInputOn[card.index]?"ACTIVE":"READY");if(mapping["type"]=="switch"){if(touchInputOn[card.index])lv_obj_add_state(card.control,LV_STATE_CHECKED);else lv_obj_clear_state(card.control,LV_STATE_CHECKED);}}
    }else {
      int c=pwmForLight[card.index];double percent=lightOn[card.index]?100:0;bool enabled=!expanded(mapping)||boardConnected(mapping["address"].as<int>()-32);
      int rgb=rgbForLight[card.index];uint32_t rgbColor=0;bool isRgb=rgb>=0;
      if(isRgb){auto &strip=rgbOutputs.strips[rgb];auto &state=strip.state;enabled=strip.ready;percent=state.on?state.brightness:0;
        rgbColor=state.pixels.empty()?0:state.rendered(0);lv_label_set_text_fmt(card.value,"RGB %.0f%% / %u px",percent,(unsigned)state.pixels.size());
        if(!lv_obj_has_state(card.control,LV_STATE_PRESSED))lv_slider_set_value(card.control,percent,LV_ANIM_OFF);
      }
      else if(c>=0){auto &channel=pwmChannels[c];enabled=channel.ready;
        if(channel.servo){percent=channel.enabled?100:0;lv_label_set_text_fmt(card.value,channel.enabled?"%.0f degrees":"Pulses disabled",channel.angle);
          if(!lv_obj_has_state(card.control,LV_STATE_PRESSED))lv_slider_set_value(card.control,channel.angle,LV_ANIM_OFF);
        }else {percent=channel.fade.value(millis());lv_label_set_text_fmt(card.value,"%.1f%% / %d Hz",percent,channel.frequency);
          if(!lv_obj_has_state(card.control,LV_STATE_PRESSED))lv_slider_set_value(card.control,percent,LV_ANIM_OFF);
        }
      }else lv_label_set_text(card.value,percent>0?"ON":"OFF");
      lv_obj_set_style_bg_color(card.indicator,enabled&&isRgb&&percent>0?lv_color_hex(rgbColor):enabled?lv_color_mix(touchAccent(),lv_color_hex(0x455165),uint8_t(percent*255/100)):lv_color_hex(0x455165),0);
    }
  }
}
#ifndef TOUCH_UI_HOST_TEST
bool touchRetry(){return TouchBoard::configureTouch();}
void touchReportStatus(){
  JsonDocument d;d["ready"]=TouchBoard::ready;d["panelReady"]=TouchBoard::panelReady;d["touchReady"]=TouchBoard::touchReady;
  d["stage"]=TouchBoard::stage;d["error"]=TouchBoard::lastError;d["errorName"]=esp_err_to_name(TouchBoard::lastError);
  d["touchBusReady"]=TouchBoard::touchBusReady;d["touchReadError"]=TouchBoard::touchReadError;
  d["touchReads"]=TouchBoard::touchReads;d["touchFailures"]=TouchBoard::touchFailures;
  JsonArray addresses=d["i2cDevices"].to<JsonArray>();
  if(TouchBoard::touchBusReady)for(int address=1;address<127;address++){
    TouchBoard::touchBus.beginTransmission(address);if(TouchBoard::touchBus.endTransmission()==0)addresses.add(address);
  }
  d["backlight"]=digitalRead(41);d["frames"]=TouchBoard::frames;d["freeHeap"]=ESP.getFreeHeap();
  Serial.print("# ");Serial.println(encode(d));
}
#endif
static void touchBegin(){
  if(!TouchBoard::begin()){Serial.println("# ERROR touchscreen init failed; web/serial still available");return;}
  lv_disp_set_theme(lv_disp_get_default(),lv_theme_default_init(lv_disp_get_default(),touchAccent(),lv_color_hex(0x79adff),true,&lv_font_montserrat_14));
  auto *screen=lv_scr_act();lv_obj_set_style_bg_color(screen,lv_color_hex(0x10151e),0);lv_obj_set_style_text_color(screen,lv_color_hex(0xe6edf5),0);
  lv_obj_clear_flag(screen,LV_OBJ_FLAG_SCROLLABLE);
  int width=lv_disp_get_hor_res(nullptr),height=lv_disp_get_ver_res(nullptr);
  touchTitle=touchLabel(screen,configurationName(config),12,10,width-24);lv_obj_set_style_text_font(touchTitle,&lv_font_montserrat_28,0);
  lv_label_set_long_mode(touchTitle,LV_LABEL_LONG_SCROLL_CIRCULAR);
  touchStatus=touchLabel(screen,"Physical + touch controls",12,48,width-24);lv_obj_set_style_text_color(touchStatus,touchAccent(),0);
  touchContent=lv_obj_create(screen);lv_obj_set_pos(touchContent,12,78);lv_obj_set_size(touchContent,width-24,height-150);
  lv_obj_set_style_bg_opa(touchContent,LV_OPA_TRANSP,0);lv_obj_set_style_border_width(touchContent,0,0);lv_obj_set_style_pad_all(touchContent,0,0);lv_obj_clear_flag(touchContent,LV_OBJ_FLAG_SCROLLABLE);
  touchNotice=touchLabel(screen,"",12,height-70,width-24);lv_obj_set_style_text_color(touchNotice,lv_color_hex(0xffce82),0);
  touchPrevious=touchButton(screen,LV_SYMBOL_LEFT,12,height-42,64);touchNext=touchButton(screen,LV_SYMBOL_RIGHT,width-76,height-42,64);
  lv_obj_add_event_cb(touchPrevious,touchPageEvent,LV_EVENT_CLICKED,(void*)(intptr_t)-1);lv_obj_add_event_cb(touchNext,touchPageEvent,LV_EVENT_CLICKED,(void*)(intptr_t)1);
  touchPageLabel=touchLabel(screen,"",(width-80)/2,height-30,80);lv_obj_set_style_text_align(touchPageLabel,LV_TEXT_ALIGN_CENTER,0);touchBuildPage();touchRefresh();
  if(config["serialProtocol"]!="bitmask16")Serial.println("# OK touchscreen ready (physical and virtual IO)");
}
static void touchLoop(){
  if(!TouchBoard::ready || uint32_t(millis()-touchLastFrame)<5)return;touchLastFrame=millis();
  if(touchRebuildPending){touchRebuildPending=false;touchPage=0;for(int i=0;i<MAX_INPUTS;i++){touchInputOn[i]=false;touchReleasePending[i]=false;touchEncoderPosition[i]=0;touchDetents[i]=TouchDetents{};}touchBuildPage();touchRefresh();}
  lv_timer_handler();
  // Bound work per frame. The keyboard queue may apply backpressure; retry
  // without dropping detents or blocking touch/serial/fade processing.
  int budget=4,index=0;
  for(JsonObject input:config["inputs"].as<JsonArray>()){
    int current=index++;auto &pending=touchDetents[current];
    if(touchReleasePending[current] && !paused && emit(input["id"].as<String>(),"release","touch"))touchReleasePending[current]=false;
    if(paused){pending.pending=0;continue;}
    while(budget>0 && pending.direction()){
      if(!emit(input["id"].as<String>(),pending.direction()>0?"cw":"ccw","touch"))break;
      pending.accept();budget--;
    }
  }
  if(uint32_t(millis()-touchLastRefresh)>=100){touchLastRefresh=millis();touchRefresh();}
}
