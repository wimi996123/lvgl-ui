#include "ui_app.h"
#include "lvgl.h"

static void OnToggle(lv_event_t *pEvent)
{
    lv_obj_t *pLabel = lv_event_get_user_data(pEvent);
    const bool enabled = lv_obj_has_state(lv_event_get_target_obj(pEvent), LV_STATE_CHECKED);
    lv_label_set_text(pLabel, enabled ? "Preview active" : "Tap to toggle");
}

bool UiApp_Init(void)
{
    lv_obj_t *pScreen = lv_screen_active();
    lv_obj_set_style_bg_color(pScreen, lv_color_hex(0x17283A), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(pScreen, LV_OPA_COVER, LV_PART_MAIN);

    lv_obj_t *pButton = lv_button_create(pScreen);
    lv_obj_set_size(pButton, 168, 56);
    lv_obj_center(pButton);
    lv_obj_set_checkable(pButton, true);

    lv_obj_t *pLabel = lv_label_create(pButton);
    lv_label_set_text(pLabel, "Tap to toggle");
    lv_obj_center(pLabel);
    lv_obj_add_event_cb(pButton, OnToggle, LV_EVENT_VALUE_CHANGED, pLabel);
    return true;
}
