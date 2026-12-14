#pragma once
#include <lvgl.h>
#include <Wire.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include "touch_panel_init.h"
#include "touch_model.h"

// LCDwiki ES3C35P / Hosyond B0H28X8SQ4, portrait 320x480.
namespace TouchBoard {
static spi_device_handle_t panel=nullptr;
static TwoWire &touchBus=Wire1;
static bool ready=false,panelReady=false,touchReady=false;
static const char *stage="not started";
static int lastError=0;
static uint32_t frames=0,touchReads=0,touchFailures=0;
static int touchReadError=0;
static bool touchBusReady=false;
static bool check(esp_err_t result,const char *operation){if(result==ESP_OK)return true;stage=operation;lastError=result;return false;}
static int maxX=320,maxY=480,maxTouches=10;
static lv_disp_draw_buf_t drawBuffer;
static bool command(uint8_t reg,const uint8_t *data=nullptr,size_t size=0){
  spi_transaction_ext_t tx={};tx.base.flags=SPI_TRANS_VARIABLE_CMD|SPI_TRANS_VARIABLE_ADDR;
  tx.base.cmd=0x02;tx.base.addr=uint32_t(reg)<<8;tx.command_bits=8;tx.address_bits=24;
  tx.base.tx_buffer=data;tx.base.length=size*8;
  digitalWrite(10,LOW);esp_err_t result=spi_device_polling_transmit(panel,&tx.base);digitalWrite(10,HIGH);
  return check(result,"panel command");
}
static void roundArea(lv_disp_drv_t *,lv_area_t *area){area->x1&=~3;area->x2|=3;}
static void flush(lv_disp_drv_t *display,const lv_area_t *area,lv_color_t *pixels){
  uint8_t x[]={uint8_t(area->x1>>8),uint8_t(area->x1),uint8_t(area->x2>>8),uint8_t(area->x2)};
  uint8_t y[]={uint8_t(area->y1>>8),uint8_t(area->y1),uint8_t(area->y2>>8),uint8_t(area->y2)};
  if(command(0x2A,x,4) && command(0x2B,y,4)){
    spi_transaction_ext_t tx={};tx.base.flags=SPI_TRANS_MODE_QIO|SPI_TRANS_VARIABLE_CMD|SPI_TRANS_VARIABLE_ADDR;
    tx.base.cmd=0x32;tx.base.addr=0x3C<<8;tx.command_bits=8;tx.address_bits=24;
    tx.base.tx_buffer=pixels;tx.base.length=lv_area_get_width(area)*lv_area_get_height(area)*16;
    digitalWrite(10,LOW);esp_err_t error=spi_device_polling_transmit(panel,&tx.base);digitalWrite(10,HIGH);
    if(!check(error,"pixel transfer"))ready=false;else frames++;
  }else ready=false;
  lv_disp_flush_ready(display);
}
static bool readRegister(uint16_t reg,uint8_t *data,size_t length){
  touchBus.beginTransmission(0x55);touchBus.write(uint8_t(reg>>8));touchBus.write(uint8_t(reg));
  touchReadError=touchBus.endTransmission(false);if(touchReadError!=0){touchFailures++;return false;}
  if(touchBus.requestFrom(uint8_t(0x55),uint8_t(length))!=length){touchReadError=-1;touchFailures++;while(touchBus.available())touchBus.read();return false;}
  touchReads++;
  for(size_t i=0;i<length;i++)data[i]=touchBus.read();return true;
}
static void readTouch(lv_indev_drv_t *,lv_indev_data_t *data){
  uint8_t report[74];int x,y;data->state=LV_INDEV_STATE_RELEASED;
  if(!touchReady)return;
  size_t length=4+maxTouches*7;
  if(readRegister(0x0010,report,length) && decodePanelTouch(report,length,x,y,maxX,maxY)){
    data->point.x=x;data->point.y=y;data->state=LV_INDEV_STATE_PRESSED;
  }
}
static bool configureTouch(){
  if(!touchBusReady)touchBusReady=touchBus.begin(38,39,100000);
  touchBus.setTimeOut(50);
  pinMode(48,OUTPUT);digitalWrite(48,HIGH);delay(5);digitalWrite(48,LOW);delay(10);digitalWrite(48,HIGH);delay(200);
  uint8_t status=0;
  touchReady=false;
  if(touchBusReady)for(int retry=0;retry<10;retry++){
    if(readRegister(0x0001,&status,1) && (status&0x0F)!=1){touchReady=true;break;}delay(50);
  }
  uint8_t dimensions[4];
  if(touchReady && readRegister(0x0005,dimensions,4)){
    int x=((dimensions[0]&0x3F)<<8)|dimensions[1],y=((dimensions[2]&0x3F)<<8)|dimensions[3];
    if(x>1&&y>1){maxX=x;maxY=y;}
  }
  uint8_t count;if(touchReady && readRegister(0x0009,&count,1) && count>=1 && count<=10)maxTouches=count;
  if(ready)stage=touchReady?"ready":"display ready; touch unavailable";
  return touchReady;
}
static bool begin(){
  // Disable amplifier; SD/audio are unused. RGB is managed by addressable_outputs.h.
  pinMode(1,OUTPUT);digitalWrite(1,HIGH);pinMode(41,OUTPUT);digitalWrite(41,LOW);
  pinMode(10,OUTPUT);digitalWrite(10,HIGH);
  spi_bus_config_t bus={};bus.mosi_io_num=11;bus.miso_io_num=13;bus.sclk_io_num=12;
  bus.quadwp_io_num=14;bus.quadhd_io_num=9;bus.max_transfer_sz=320*20*2;
  bus.flags=SPICOMMON_BUSFLAG_MASTER|SPICOMMON_BUSFLAG_QUAD;
  stage="SPI bus";if(!check(spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_CH_AUTO),stage))return false;
  spi_device_interface_config_t device={};device.clock_speed_hz=40000000;device.spics_io_num=-1;
  device.mode=0;device.flags=SPI_DEVICE_HALFDUPLEX;device.queue_size=1;
  stage="SPI device";if(!check(spi_bus_add_device(SPI2_HOST,&device,&panel),stage))return false;
  stage="panel initialization";
  if(!command(0x01))return false;delay(150);
  for(const auto &entry:touchPanelInit)if(!command(entry.command,entry.data,entry.length))return false;
  uint8_t format=0x55,orientation=0;
  if(!command(0x3A,&format,1)||!command(0x36,&orientation,1)||!command(0x21)||!command(0x11))return false;
  delay(150);if(!command(0x29))return false;
  panelReady=true;digitalWrite(41,HIGH);
  stage="touch initialization";
  configureTouch();
  auto *buffer=(lv_color_t*)heap_caps_malloc(320*20*sizeof(lv_color_t),MALLOC_CAP_DMA|MALLOC_CAP_INTERNAL);
  stage="DMA buffer";if(!buffer){lastError=ESP_ERR_NO_MEM;return false;}
  lv_init();lv_disp_draw_buf_init(&drawBuffer,buffer,nullptr,320*20);
  static lv_disp_drv_t display;lv_disp_drv_init(&display);display.hor_res=320;display.ver_res=480;
  display.draw_buf=&drawBuffer;display.flush_cb=flush;display.rounder_cb=roundArea;lv_disp_drv_register(&display);
  static lv_indev_drv_t input;lv_indev_drv_init(&input);input.type=LV_INDEV_TYPE_POINTER;input.read_cb=readTouch;lv_indev_drv_register(&input);
  ready=true;stage=touchReady?"ready":"display ready; touch unavailable";return true;
}
}
