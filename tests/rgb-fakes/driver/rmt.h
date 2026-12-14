#pragma once
#include <stdint.h>
#include <vector>
constexpr int RMT_CHANNEL_0=0,RMT_MODE_TX=0,RMT_IDLE_LEVEL_LOW=0;
struct rmt_item32_t{unsigned duration0=0,level0=0,duration1=0,level1=0;};
struct rmt_config_t{int rmt_mode,channel,gpio_num,clk_div,mem_block_num;struct{bool idle_output_en;int idle_level;}tx_config;};
inline int rmtPin=-1;inline bool installed=false,failTransfer=false;
inline std::vector<rmt_item32_t> transmitted;
inline int rmt_config(rmt_config_t *c){rmtPin=c->gpio_num;return 0;}
inline int rmt_driver_install(int,int,int){installed=true;return 0;}
inline int rmt_driver_uninstall(int){installed=false;return 0;}
inline int rmt_set_gpio(int,int,int pin,bool){rmtPin=pin;return 0;}
inline int rmt_write_items(int,const rmt_item32_t *items,int count,bool){if(failTransfer)return -1;transmitted.assign(items,items+count);return 0;}
