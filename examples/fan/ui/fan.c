#include "fan.h"
#include "lvgl.h"

static const FanPort *fan;
static lv_obj_t *speed;

void Fan_Refresh(void)
{
    lv_label_set_text_fmt(speed, "%u RPM", fan->read_rpm(fan->context));
}

static void OnClick(lv_event_t *event)
{
    (void)event;
    fan->toggle(fan->context);
    Fan_Refresh();
}

bool Fan_Create(const FanPort *port)
{
    if (!port || !port->read_rpm || !port->toggle) return false;
    fan = port;
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x102638), 0);
    speed = lv_label_create(screen);
    lv_obj_set_style_text_color(speed, lv_color_hex(0x90F4D8), 0);
    Fan_Refresh();
    lv_obj_align(speed, LV_ALIGN_CENTER, 0, -54);

    lv_obj_t *button = lv_button_create(screen);
    lv_obj_set_size(button, 160, 52);
    lv_obj_center(button);
    lv_obj_add_event_cb(button, OnClick, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, "Toggle fan");
    lv_obj_center(label);
    return true;
}
