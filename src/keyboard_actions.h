#pragma once
#include <USBHIDKeyboard.h>
extern USBHIDKeyboard Keyboard;
struct KeyMessage { char text[129]; bool dvorak; };
QueueHandle_t keyQueue;
uint8_t hostKey(uint8_t c, bool dvorak) {
  if(!dvorak || c>=128)return c;
  // Reverse the host's Dvorak translation, using the US physical-key map.
  const char *us="qwertyuiop[]asdfghjkl;'zxcvbnm,./-=QWERTYUIOP{}ASDFGHJKL:\"ZXCVBNM<>?_+";
  const char *dv="',.pyfgcrl/=aoeuidhtns-;qjkxbmwvz[]\"<>PYFGCRL?+AOEUIDHTNS_:QJKXBMWVZ{}";
  for(unsigned i=0;dv[i];i++)if(uint8_t(dv[i])==c)return us[i];
  return c;
}
int keyCode(String token) {
  token.trim();
  if(token.length()==1 && !isDigit(token[0])) return uint8_t(token[0]);
  token.toUpperCase();
  const char *names[]={"CTRL","SHIFT","ALT","GUI","WIN","ENTER","RETURN","TAB","ESC","BACKSPACE","CAPS","CAPSLOCK","INS","INSERT","DEL","DELETE","HOME","END","PAGEUP","PAGEDOWN","UP","DOWN","LEFT","RIGHT","MENU"};
  const uint8_t codes[]={KEY_LEFT_CTRL,KEY_LEFT_SHIFT,KEY_LEFT_ALT,KEY_LEFT_GUI,KEY_LEFT_GUI,KEY_RETURN,KEY_RETURN,KEY_TAB,KEY_ESC,KEY_BACKSPACE,KEY_CAPS_LOCK,KEY_CAPS_LOCK,KEY_INSERT,KEY_INSERT,KEY_DELETE,KEY_DELETE,KEY_HOME,KEY_END,KEY_PAGE_UP,KEY_PAGE_DOWN,KEY_UP_ARROW,KEY_DOWN_ARROW,KEY_LEFT_ARROW,KEY_RIGHT_ARROW,0xED}; // Application/Menu usage 0x65 + Arduino offset 0x88
  for(unsigned i=0;i<sizeof(codes);i++)if(token==names[i])return codes[i];
  if(token.startsWith("F")){String n=token.substring(1);int f=n.toInt();if(n==String(f)&&f>=1&&f<=12)return KEY_F1+f-1;}
  if(!token.length())return -1;
  for(unsigned i=0;i<token.length();i++)if(!isDigit(token[i]))return -1;
  int n=token.toInt();return n>=1 && n<=255?n:-1;
}
bool validKeys(String text) {
  if(!text.startsWith("ascii:"))return true;
  text=text.substring(6); if(!text.length())return false;
  int start=0;
  for(unsigned i=0;i<=text.length();i++)if(i==text.length()||text[i]==','||text[i]=='+'){
    if(keyCode(text.substring(start,i))<0)return false;start=i+1;
  }
  return true;
}
void keyboardWorker(void*) {
  KeyMessage job;
  for(;;)if(xQueueReceive(keyQueue,&job,portMAX_DELAY)==pdTRUE){
    String text=job.text;
    if(text.startsWith("type:")){
      text=text.substring(5);
      for(unsigned i=0;i<text.length();i++){
        if(text[i]=='\\' && i+1<text.length() && text[i+1]=='n'){Keyboard.write(KEY_RETURN);i++;}
        else Keyboard.write(hostKey(uint8_t(text[i]),job.dvorak));
        vTaskDelay(pdMS_TO_TICKS(8));
      }
    }else{
      text=text.substring(6);int start=0;
      for(unsigned i=0;i<=text.length();i++)if(i==text.length()||text[i]==','||text[i]=='+'){
        Keyboard.press(hostKey(keyCode(text.substring(start,i)),job.dvorak));start=i+1;
        if(i==text.length()||text[i]==','){vTaskDelay(pdMS_TO_TICKS(15));Keyboard.releaseAll();vTaskDelay(pdMS_TO_TICKS(15));}
      }
    }
    Keyboard.releaseAll();
  }
}
bool sendMessage(const String &msg, bool dvorak=false) {
  if(msg.startsWith("type:")||msg.startsWith("ascii:")){
    if(!validKeys(msg))return false;
    KeyMessage job={};job.dvorak=dvorak;msg.toCharArray(job.text,sizeof(job.text));
    return xQueueSend(keyQueue,&job,0)==pdTRUE;
  }
  if(msg.length())Serial.println(msg);
  return true;
}
