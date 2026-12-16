#pragma once
#include <stdint.h>
#include <algorithm>

// Ordered, deterministic layout. Page count wins; ties prefer intact button
// runs and balanced page populations. Only visible widgets are instantiated.
struct TouchLayout {
  static constexpr int LIMIT=262,VISIBLE=20,GAP=8,MIN_BUTTON=64,CARD_HEIGHT=104;
  struct Rect {int page=0,x=0,y=0,width=0,height=0;bool button=false;Rect(){} Rect(int p,int xx,int yy,int w,int h,bool b):page(p),x(xx),y(yy),width(w),height(h),button(b){} } items[LIMIT];
  int count=0,pages=1,width=296,height=330;
  int minimum[LIMIT+1],next[LIMIT+1],cuts[LIMIT+1];int64_t cost[LIMIT+1];
  int compactColumns(int n)const{return std::min(n,4);}
  int groupHeight(int n,int columns,int side)const{int rows=(n+columns-1)/columns;return rows*side+(rows-1)*GAP;}
  int minimumHeight(int first,int end)const{
    int used=0,groups=0;
    for(int i=first;i<end;){
      if(groups++)used+=GAP;
      if(!items[i].button){int run=1;while(i+run<end&&!items[i+run].button)run++;used+=((run+1)/2)*CARD_HEIGHT+((run-1)/2)*GAP;i+=run;continue;}
      int run=1;while(i+run<end&&items[i+run].button)run++;
      int cols=compactColumns(run);if((width-(cols-1)*GAP)/cols<MIN_BUTTON)return height+1;
      used+=groupHeight(run,cols,MIN_BUTTON);i+=run;
    }return used;
  }
  void build(int total,int availableWidth=296,int availableHeight=330){
    count=std::min(total,LIMIT);width=availableWidth;height=availableHeight;
    minimum[count]=0;cost[count]=0;cuts[count]=0;next[count]=count;
    for(int i=count-1;i>=0;i--){
      minimum[i]=LIMIT+1;
      for(int end=i+1;end<=count&&end-i<=VISIBLE;end++){
        if(minimumHeight(i,end)>height)break;
        minimum[i]=std::min(minimum[i],1+minimum[end]);
      }
      cost[i]=INT64_MAX;cuts[i]=LIMIT+1;
      for(int end=i+1;end<=count&&end-i<=VISIBLE;end++){
        if(minimumHeight(i,end)>height)break;
        if(1+minimum[end]!=minimum[i])continue;
        int imbalance=(end-i)*minimum[i]-(count-i);
        int64_t score=cost[end]+int64_t(imbalance)*imbalance*100;
        int split=cuts[end]+(end<count&&items[end-1].button&&items[end].button?1:0);
        if(split<cuts[i] || (split==cuts[i] && score<cost[i])){cuts[i]=split;cost[i]=score;next[i]=end;}
      }
    }
    pages=count?minimum[0]:1;
    for(int first=0,page=0;first<count;page++){
      int end=next[first];place(first,end,page);first=end;
    }
  }
  void place(int first,int end,int page){
    struct Group{int first,count,cols,side;bool buttons;};Group groups[VISIBLE];int n=0,used=0;
    for(int i=first;i<end;){
      int run=1;bool buttons=items[i].button;while(i+run<end&&items[i+run].button==buttons)run++;
      groups[n++]={i,run,buttons?compactColumns(run):std::min(run,2),buttons?MIN_BUTTON:CARD_HEIGHT,buttons};i+=run;
    }
    auto usedHeight=[&](){int h=(n-1)*GAP;for(int g=0;g<n;g++)h+=groups[g].buttons?groupHeight(groups[g].count,groups[g].cols,groups[g].side):groupHeight(groups[g].count,groups[g].cols,CARD_HEIGHT);return h;};
    for(int g=0;g<n;g++){
      auto &group=groups[g];if(!group.buttons||group.count<3)continue;
      int other=usedHeight()-groupHeight(group.count,group.cols,group.side),bestCols=group.cols,bestSide=group.side;
      int compactMax=(width-(group.cols-1)*GAP)/group.cols;
      // Three buttons form two above one, centered, whenever both rows fit.
      if(group.count==3){
        if(groupHeight(3,2,MIN_BUTTON)+other<=height)group.cols=2;
        continue;
      }
      for(int cols=2;cols<=4;cols++){
        int rows=(group.count+cols-1)/cols;
        int side=std::min((width-(cols-1)*GAP)/cols,(height-other-(rows-1)*GAP)/rows);
        if(side>bestSide){bestSide=side;bestCols=cols;}
      }
      // Four buttons prefer a clearly larger, balanced 2x2 grid when it fits.
      if(group.count==4){
        int side=std::min((width-GAP)/2,(height-other-GAP)/2);
        if(side>=compactMax+8){bestCols=2;bestSide=side;}else bestCols=4;
      }
      if(bestCols!=group.cols && bestSide>=MIN_BUTTON){group.cols=bestCols;group.side=MIN_BUTTON;}
    }
    used=usedHeight();
    // Grow squares evenly, respecting both row height and screen width.
    for(;;){int chosen=-1;
      for(int g=0;g<n;g++){
        auto &group=groups[g];if(!group.buttons)continue;
        int rows=(group.count+group.cols-1)/group.cols;
        if((group.side+1)*group.cols+(group.cols-1)*GAP>width||used+rows>height)continue;
        if(chosen<0||group.side<groups[chosen].side)chosen=g;
      }
      if(chosen<0)break;auto &group=groups[chosen];used+=(group.count+group.cols-1)/group.cols;group.side++;
    }
    int y=(height-used)/2;
    for(int g=0;g<n;g++){
      auto &group=groups[g];
      if(!group.buttons){
        int tileWidth=std::min(144,(width-GAP)/2);
        for(int i=0;i<group.count;i++){
          int row=i/group.cols,col=i%group.cols,cols=std::min(group.cols,group.count-row*group.cols);
          items[group.first+i]=Rect(page,(width-cols*tileWidth-(cols-1)*GAP)/2+col*(tileWidth+GAP),y+row*(CARD_HEIGHT+GAP),tileWidth,CARD_HEIGHT,false);
        }
        y+=groupHeight(group.count,group.cols,CARD_HEIGHT)+GAP;continue;
      }
      for(int i=0;i<group.count;i++){
        int row=i/group.cols,column=i%group.cols,columns=std::min(group.cols,group.count-row*group.cols);
        int rowWidth=columns*group.side+(columns-1)*GAP;
        items[group.first+i]={page,(width-rowWidth)/2+column*(group.side+GAP),y+row*(group.side+GAP),group.side,group.side,true};
      }
      y+=groupHeight(group.count,group.cols,group.side)+GAP;
    }
  }
};
