#include "panel.h"
#include "lvgl.h"

/* Fixed 800x360 HMI. Only the adapter knows where measurements come from. */
#define INK 0x08151f
#define PANEL 0x112735
#define DIM 0x284453
#define MUTED 0x9db9c9
#define WHITE 0xf2f8ff
#define MINT 0x62f4cb
#define GOLD 0xffbd62
static const AirPort *service;
static lv_obj_t *screen, *meter, *digits[4][7], *modes[3], *titles[3];
static lv_obj_t *watts, *flow, *bars[16];

static void paint(lv_obj_t *o, unsigned color)
{
    lv_obj_set_style_bg_color(o,lv_color_hex(color),0);
    lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
}
static lv_obj_t *box(int x, int y, int w, int h, int radius, unsigned color)
{
    lv_obj_t *o = lv_obj_create(screen);
    lv_obj_remove_style_all(o);
    lv_obj_set_scrollable(o,false);
    lv_obj_set_clickable(o,false);
    lv_obj_set_pos(o,x,y);
    lv_obj_set_size(o,w,h);
    lv_obj_set_style_radius(o,radius,0);
    paint(o,color);
    return o;
}
static lv_obj_t *text(int x, int y, int width, const char *str, unsigned color, bool big)
{
    lv_obj_t *o = lv_label_create(screen);
    lv_obj_set_pos(o,x,y);
    if (big) lv_obj_set_style_text_font(o,&lv_font_montserrat_24,0);
    if (width) {
        lv_obj_set_width(o,width);
        lv_obj_set_style_text_align(o,LV_TEXT_ALIGN_CENTER,0);
    }
    lv_obj_set_style_text_color(o,lv_color_hex(color),0);
    lv_label_set_text(o,str);
    return o;
}
static void press(lv_event_t *event)
{
    for (int i=0; i<3; ++i) {
        if (lv_event_get_target_obj(event) == modes[i]) {
            service->select(service->context,(AirMode)i);
            Air_Refresh();
        }
    }
}
void Air_Refresh(void)
{
    static const unsigned mask[] = {63,6,91,79,102,109,125,7,127,111};
    AirStatus s = service->read(service->context);
    unsigned color = s.mode == BOOST ? GOLD : MINT;
    lv_arc_set_value(meter,s.rpm > 4000 ? 4000 : (int)s.rpm);
    lv_obj_set_style_arc_color(meter,lv_color_hex(color),LV_PART_INDICATOR);
    unsigned rpm = s.rpm > 9999 ? 9999 : s.rpm;
    for (int i=3; i>=0; --i, rpm/=10)
        for (int j=0; j<7; ++j)
            paint(digits[i][j], (mask[rpm%10] & (1u<<j)) ? WHITE : 0x142936);
    lv_label_set_text_fmt(watts,"%u W",s.watts);
    lv_label_set_text_fmt(flow,"%u m3/h",s.flow);
    for (int i=0; i<16; ++i) paint(bars[i],s.rpm > (unsigned)i*250 ? color : DIM);
    for (int i=0; i<3; ++i) {
        bool active = s.mode == (AirMode)i;
        paint(modes[i],active ? color : PANEL);
        lv_obj_set_style_text_color(titles[i],lv_color_hex(active ? INK : WHITE),0);
    }
}

bool Air_Create(const AirPort *port)
{
    if (!port || !port->read || !port->select) return false;
    service = port;
    screen = lv_screen_active();
    paint(screen,INK);
    for (int i=0; i<3; ++i) box(28+9*i,26-i*4,5,12+i*4,2,MINT);
    text(66,14,0,"Air control",WHITE,true);
    box(650,18,122,26,13,0x173e40);
    text(650,22,122,"ZONE   /   01",MINT,false);
    box(28,58,744,1,0,DIM);
    meter = lv_arc_create(screen);
    lv_obj_remove_style_all(meter);
    lv_obj_set_clickable(meter,false);
    lv_obj_set_pos(meter,44,79);
    lv_obj_set_size(meter,258,258);
    lv_arc_set_rotation(meter,135);
    lv_arc_set_bg_angles(meter,0,270);
    lv_arc_set_range(meter,0,4000);
    lv_obj_set_style_arc_width(meter,13,LV_PART_MAIN);
    lv_obj_set_style_arc_width(meter,13,LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(meter,lv_color_hex(DIM),LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(meter,true,LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(meter,true,LV_PART_INDICATOR);
    text(44,135,258,"FAN SPEED",MUTED,false);
    static const int segments[][4] = {{4,0,23,5},{26,4,5,21},{26,29,5,21},
        {4,49,23,5},{0,29,5,21},{0,4,5,21},{4,24,23,5}};
    for (int i=0; i<4; ++i) for (int j=0; j<7; ++j) {
        const int *r = segments[j];
        digits[i][j] = box(100+i*38+r[0],173+r[1],r[2],r[3],2,WHITE);
    }
    text(44,245,258,"RPM",MUTED,false);
    text(44,311,258,"0     /     4000",MUTED,false);
    box(346,81,203,95,14,PANEL);
    box(561,81,211,95,14,PANEL);
    text(366,99,0,"AIRFLOW",MUTED,false);
    text(581,99,0,"POWER",MUTED,false);
    flow = text(366,127,0,"",WHITE,true);
    watts = text(581,127,0,"",WHITE,true);
    for (int i=0; i<16; ++i) bars[i] = box(346+27*i,199,21,10,3,DIM);
    text(346,235,0,"OPERATING MODE",MUTED,false);
    static const char *names[] = {"ECO","AUTO","BOOST"};
    for (int i=0; i<3; ++i) {
        int x = 346+i*145;
        modes[i] = box(x,265,136,62,12,PANEL);
        lv_obj_set_clickable(modes[i],true);
        lv_obj_add_event_cb(modes[i],press,LV_EVENT_CLICKED,NULL);
        titles[i] = text(x,287,136,names[i],WHITE,false);
        lv_obj_set_clickable(titles[i],false);
    }
    Air_Refresh();
    return true;
}
