#pragma once
#include <Arduino.h>
#include <driver/rmt.h>
#include <driver/gpio.h>
#include <esp_heap_caps.h>
#include "rgb_model.h"
// One RMT transmitter is reused across strips. Buffers retain unscaled colors,
// so brightness changes and off/on cycles cannot progressively lose precision.
struct AddressableOutputs {
  struct Strip {RgbState state;int pin=-1;bool ready=false;} strips[MAX_STRIPS];
  rmt_item32_t *items=nullptr;int itemCapacity=0,activePin=-1;bool installed=false;
  bool show(int slot){
    auto &strip=strips[slot];if(!strip.ready)return false;
    if(activePin!=strip.pin){
      if(activePin>=0){gpio_reset_pin((gpio_num_t)activePin);gpio_set_direction((gpio_num_t)activePin,GPIO_MODE_OUTPUT);gpio_set_level((gpio_num_t)activePin,0);}
      if(rmt_set_gpio(RMT_CHANNEL_0,RMT_MODE_TX,(gpio_num_t)strip.pin,false)!=ESP_OK){strip.ready=false;return false;}activePin=strip.pin;
    }
    int index=0;for(size_t pixel=0;pixel<strip.state.pixels.size();pixel++){
      uint32_t color=strip.state.rendered(pixel);uint8_t bytes[]={uint8_t(color>>8),uint8_t(color>>16),uint8_t(color)};
      for(auto byte:bytes)for(int bit=7;bit>=0;bit--){bool high=byte&(1u<<bit);auto &item=items[index++];item.level0=1;item.duration0=high?32:16;item.level1=0;item.duration1=high?18:34;}
    }
    if(rmt_write_items(RMT_CHANNEL_0,items,index,true)!=ESP_OK){strip.ready=false;return false;}
    delayMicroseconds(300);return true;
  }
  bool begin(int slot,int pin,int count,uint32_t color,int brightness){
    auto &strip=strips[slot];strip.pin=pin;strip.state.begin(count,color,brightness);
    if(count*24>itemCapacity){auto *next=(rmt_item32_t*)heap_caps_malloc(count*24*sizeof(rmt_item32_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);if(!next)return false;free(items);items=next;itemCapacity=count*24;}
    if(!installed){rmt_config_t c={};c.rmt_mode=RMT_MODE_TX;c.channel=RMT_CHANNEL_0;c.gpio_num=(gpio_num_t)pin;c.clk_div=2;c.mem_block_num=1;c.tx_config.idle_output_en=true;c.tx_config.idle_level=RMT_IDLE_LEVEL_LOW;
      if(rmt_config(&c)!=ESP_OK || rmt_driver_install(RMT_CHANNEL_0,0,0)!=ESP_OK)return false;installed=true;activePin=pin;
    }
    strip.ready=true;return show(slot);
  }
  void end(){
    for(int i=0;i<MAX_STRIPS;i++)if(strips[i].ready){strips[i].state.on=false;show(i);}
    if(installed)rmt_driver_uninstall(RMT_CHANNEL_0);
    for(auto &strip:strips){if(strip.pin>=0){gpio_reset_pin((gpio_num_t)strip.pin);gpio_set_direction((gpio_num_t)strip.pin,GPIO_MODE_OUTPUT);gpio_set_level((gpio_num_t)strip.pin,0);}strip=Strip{};}
    installed=false;activePin=-1;free(items);items=nullptr;itemCapacity=0;
  }
};
