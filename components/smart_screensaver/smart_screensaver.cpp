#include "smart_screensaver.h"
#include <cstdio>
#include <algorithm>
#include <cstdlib>
#include <string>
namespace esphome::smart_screensaver {
using tessera::Font;
namespace ui = tessera::ui;
class Board : public tessera::Saver {
 public:
 void show(const tessera::SaverContext &c) override {
  int w=c.width, h=c.height, p=ui::mm(3), a=w-2*p;
  count_=std::max(1,std::min(5,c.options["count"] | 3));
  bool clock=c.options["clock"] | true, date=c.options["date"] | true;
  int half=h/2, body=ui::line_height(Font::BODY), title=ui::line_height(Font::TITLE);
  int climate_y=half-p-title-body;
  int y=p;
  if(clock){
   Font cf=Font::HEADLINE;
   // Use the largest native clock font fitting above the climate strip.
   int budget=std::max(1,climate_y-y-(date?body:0)-p);
   for(Font f:{Font::DIGITS_LARGE,Font::VALUE,Font::HEADLINE}){
    if(ui::covers("88:88",f) && ui::text_width("88:88",f)<=a && ui::line_height(f)<=budget){cf=f;break;}
   }
   clock_=label(c.parent,cf,p,y,a,LV_TEXT_ALIGN_CENTER);
   y+=ui::line_height(cf);
  }
  if(date){ date_=label(c.parent,Font::BODY,p,y,a,LV_TEXT_ALIGN_CENTER); ui::set_color(date_,theme::INK_SOFT); }
  const char *names[]={"Temperatur","CO2","Feuchtigkeit"};
  for(int i=0;i<3;i++){
   readings_[i]=label(c.parent,Font::TITLE,p+i*a/3,climate_y,a/3,LV_TEXT_ALIGN_CENTER);
   ui::set_text(readings_[i],"--");
   auto *name=label(c.parent,Font::BODY,p+i*a/3,climate_y+title,a/3,LV_TEXT_ALIGN_CENTER);
   ui::set_text(name,names[i]); ui::set_color(name,theme::INK_SOFT);
  }
  auto *rule=ui::block(c.parent,theme::LINE);
  lv_obj_set_size(rule,a,2); lv_obj_set_pos(rule,p,half);
  y=half+ui::mm(1);
  title_=label(c.parent,Font::BODY,p,y,a,LV_TEXT_ALIGN_LEFT);
  ui::set_color(title_,theme::INK_SOFT); y+=body+ui::mm(1);
  status_=label(c.parent,Font::BODY,p,h-p-body,a,LV_TEXT_ALIGN_CENTER);
  ui::set_text(status_,"Warte auf HA");
  int available=std::max(1,h-p-body-y);
  int rh=std::max(1,std::min(available/count_,title+ui::mm(2)));
  Font f=rh>=title?Font::TITLE:Font::BODY;
  for(int i=0;i<count_;i++){
   int yy=y+i*rh;
   lines_[i]=label(c.parent,f,p,yy,a/10,LV_TEXT_ALIGN_LEFT);
   dest_[i]=label(c.parent,f,p+a/10,yy,a*13/20,LV_TEXT_ALIGN_LEFT);
   times_[i]=label(c.parent,f,p+a*3/4,yy,a/4,LV_TEXT_ALIGN_RIGHT);
  }
  notice_=label(c.parent,f,p,y+(count_-1)*rh,a,LV_TEXT_ALIGN_LEFT);
  lv_obj_add_flag(notice_,LV_OBJ_FLAG_HIDDEN);
 }
 void on_state(JsonObjectConst data) override {
  auto a=data["attributes"].as<JsonObjectConst>();
  if(a.isNull()) a=data;
  received_=!a["station"].isNull() || !a["readings"].isNull();
  ui::set_text(title_,a["station"] | "OEV");
  for(int i=0;i<3;i++) ui::set_text(readings_[i],a["readings"][i] | "--");
  const char *co2=a["readings"][1] | "";
  int ppm=atoi(co2);
  ui::set_tone(readings_[1],ppm<=0?tessera::Tone::NORMAL:ppm>1500?tessera::Tone::ALERT:ppm>1000?tessera::Tone::BUSY:tessera::Tone::GOOD,theme::INK);
  n_=0;
  for(int i=1;i<=5;i++){
   char key[24]; snprintf(key,sizeof(key),"departure_%d",i);
   uint32_t at=stamp(a[key]); if(!at) continue;
   auto &v=rows_[n_++]; v.at=at;
   snprintf(v.line,sizeof(v.line),"%s","9");
   snprintf(key,sizeof(key),"destination_%d",i); snprintf(v.to,sizeof(v.to),"%s",a[key] | "");
  }
  snprintf(message_,sizeof(message_),"%s",a["notice"] | "");
  updated_=stamp(a["updated_at"]);
  on_tick(tessera::epoch());
 }
 void on_tick(uint32_t epoch) override {
  if(clock_) ui::set_text(clock_,epoch?tessera::clock_text(epoch):"--:--");
  if(date_) ui::set_text(date_,epoch?tessera::date_text(epoch):"");
  int j=0;
  bool fresh=epoch && updated_ && epoch>=updated_ && epoch-updated_<=120;
  ui::set_text(status_,!received_?"Keine HA-Daten":!epoch?"Uhr nicht synchron":!updated_?"Zeitstempel fehlt":!fresh?"Datenstand pruefen":n_==0?"Keine Abfahrten":"");
  for(int i=0;i<count_;i++){
   while(j<n_ && (!rows_[j].at || (fresh && rows_[j].at<epoch))) j++;
   if(j<n_){auto &r=rows_[j++]; char t[20]; if(fresh) snprintf(t,sizeof(t),"%lu min",(unsigned long)((r.at-epoch)/60)); else snprintf(t,sizeof(t),"%s",tessera::clock_text(r.at).c_str()); ui::set_text(lines_[i],r.line);ui::set_text(dest_[i],r.to);ui::set_text(times_[i],t);}
   else {ui::set_text(lines_[i],"");ui::set_text(dest_[i],"");ui::set_text(times_[i],"--");}
  }
  bool show=fresh && message_[0] && epoch%20>=10;
  for(auto *v:{lines_[count_-1],dest_[count_-1],times_[count_-1]}){if(show)lv_obj_add_flag(v,LV_OBJ_FLAG_HIDDEN);else lv_obj_remove_flag(v,LV_OBJ_FLAG_HIDDEN);}
  if(show){ui::set_text(notice_,message_);lv_obj_remove_flag(notice_,LV_OBJ_FLAG_HIDDEN);}else lv_obj_add_flag(notice_,LV_OBJ_FLAG_HIDDEN);
 }
 private:
 static uint32_t stamp(JsonVariantConst v){ if(v.is<const char*>()) return static_cast<uint32_t>(strtoul(v.as<const char*>(),nullptr,10)); return v | 0U; }
 bool received_=false;
 lv_obj_t *status_{};
 lv_obj_t *label(lv_obj_t *p,Font f,int x,int y,int w,lv_text_align_t align){auto *v=ui::label(p,f,theme::INK);lv_obj_set_size(v,w,ui::line_height(f));lv_obj_set_pos(v,x,y);lv_obj_set_style_text_align(v,align,0);return v;}
 struct Row {char line[12]{},to[64]{};uint32_t at=0;}; Row rows_[5]; int n_=0,count_=3; uint32_t updated_=0; char message_[64]{};
 lv_obj_t *clock_{},*date_{},*title_{},*notice_{},*readings_[3]{},*lines_[5]{},*dest_[5]{},*times_[5]{};
};
void SmartScreensaver::setup(){add_saver("board",tessera::SaverStep::OWN,[](){return new Board();});}
}
