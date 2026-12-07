#include "smart_screensaver.h"
#include <cstdio>
#include <algorithm>
namespace esphome::smart_screensaver {
using tessera::Font;
namespace ui = tessera::ui;
class Board : public tessera::Saver {
 public:
 void show(const tessera::SaverContext &c) override {
  int w=c.width, h=c.height, p=ui::mm(3), a=w-2*p;
  count_=std::max(1,std::min(5,c.options["count"] | 3));
  bool clock=c.options["clock"] | true, date=c.options["date"] | true;
  int y=p;
  if(clock){ clock_=label(c.parent,Font::DIGITS,p,y,a,LV_TEXT_ALIGN_CENTER); y+=ui::line_height(Font::DIGITS); }
  if(date){ date_=label(c.parent,Font::BODY,p,y,a,LV_TEXT_ALIGN_CENTER); y+=ui::line_height(Font::BODY); }
  y+=ui::px(4);
  for(int i=0;i<3;i++) readings_[i]=label(c.parent,Font::BODY,p+i*a/3,y,a/3,LV_TEXT_ALIGN_CENTER);
  y+=ui::line_height(Font::BODY)+ui::px(8);
  title_=label(c.parent,Font::TITLE,p,y,a,LV_TEXT_ALIGN_LEFT); y+=ui::line_height(Font::TITLE);
  int rh=std::max(1,(h-p-y)/count_);
  Font f= rh>=ui::line_height(Font::TITLE)?Font::TITLE:Font::BODY;
  for(int i=0;i<count_;i++){
   int yy=y+i*rh;
   lines_[i]=label(c.parent,f,p,yy,a/8,LV_TEXT_ALIGN_LEFT);
   dest_[i]=label(c.parent,f,p+a/8,yy,a*5/8,LV_TEXT_ALIGN_LEFT);
   times_[i]=label(c.parent,f,p+a*3/4,yy,a/4,LV_TEXT_ALIGN_RIGHT);
  }
  notice_=label(c.parent,f,p,y+(count_-1)*rh,a,LV_TEXT_ALIGN_LEFT);
  lv_obj_add_flag(notice_,LV_OBJ_FLAG_HIDDEN);
 }
 void on_state(JsonObjectConst data) override {
  auto a=data["attributes"];
  ui::set_text(title_,a["station"] | "");
  for(int i=0;i<3;i++) ui::set_text(readings_[i],a["readings"][i] | "");
  n_=0;
  for(JsonObjectConst r:a["rows"].as<JsonArrayConst>()){
   if(n_>=5) break;
   auto &v=rows_[n_++]; snprintf(v.line,sizeof(v.line),"%s",r["line"] | ""); snprintf(v.to,sizeof(v.to),"%s",r["to"] | ""); v.at=r["at"] | 0U;
  }
  snprintf(message_,sizeof(message_),"%s",a["notice"] | "");
  updated_=a["updated_at"] | 0U;
  on_tick(tessera::epoch());
 }
 void on_tick(uint32_t epoch) override {
  if(clock_) ui::set_text(clock_,epoch?tessera::clock_text(epoch):"--:--");
  if(date_) ui::set_text(date_,epoch?tessera::date_text(epoch):"");
  int j=0;
  bool fresh=epoch && updated_ && epoch<=updated_+90;
  for(int i=0;i<count_;i++){
   while(j<n_ && rows_[j].at<epoch) j++;
   if(fresh && j<n_){auto &r=rows_[j++]; char t[20]; snprintf(t,sizeof(t),"%lu'",(unsigned long)((r.at-epoch)/60)); ui::set_text(lines_[i],r.line);ui::set_text(dest_[i],r.to);ui::set_text(times_[i],t);}
   else {ui::set_text(lines_[i],"");ui::set_text(dest_[i],"");ui::set_text(times_[i],"--");}
  }
  bool show=fresh && message_[0] && epoch%20>=10;
  for(auto *v:{lines_[count_-1],dest_[count_-1],times_[count_-1]}){if(show)lv_obj_add_flag(v,LV_OBJ_FLAG_HIDDEN);else lv_obj_remove_flag(v,LV_OBJ_FLAG_HIDDEN);}
  if(show){ui::set_text(notice_,message_);lv_obj_remove_flag(notice_,LV_OBJ_FLAG_HIDDEN);}else lv_obj_add_flag(notice_,LV_OBJ_FLAG_HIDDEN);
 }
 private:
 lv_obj_t *label(lv_obj_t *p,Font f,int x,int y,int w,lv_text_align_t align){auto *v=ui::label(p,f,theme::INK);lv_obj_set_size(v,w,ui::line_height(f));lv_obj_set_pos(v,x,y);lv_obj_set_style_text_align(v,align,0);return v;}
 struct Row {char line[12]{},to[64]{};uint32_t at=0;}; Row rows_[5]; int n_=0,count_=3; uint32_t updated_=0; char message_[64]{};
 lv_obj_t *clock_{},*date_{},*title_{},*notice_{},*readings_[3]{},*lines_[5]{},*dest_[5]{},*times_[5]{};
};
void SmartScreensaver::setup(){add_saver("board",tessera::SaverStep::OWN,[](){return new Board();});}
}
