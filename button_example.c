/**
 * @file button_combo_example.c
 * @author liu (lbq08@foxmail.com)
 * @brief 组合按键使用示例
 * @date 2025-12-22
 *
 * @copyright Copyright (c) 2025 liu
 * For study and research only
 */

#include "button.h"

#include <stdio.h>

/*============================================================================
 *                              示例配置
 *============================================================================*/

/* 按键ID定义 */
#define KEY_UP     1
#define KEY_DOWN   2
#define KEY_LEFT   3
#define KEY_RIGHT  4
#define KEY_SELECT 5
#define KEY_BACK   6

/* 组合按键ID定义 */
#define COMBO_RESET      1 /* UP + DOWN + SELECT 重置组合 */
#define COMBO_DEBUG_MODE 2 /* LEFT + RIGHT + BACK 调试模式 */
#define COMBO_QUICK_EXIT 3 /* UP + SELECT 快速退出 */

/*============================================================================
 *                              全局变量
 *============================================================================*/

/* 按键实例 */
static Button_t g_key_up;
static Button_t g_key_down;
static Button_t g_key_left;
static Button_t g_key_right;
static Button_t g_key_select;
static Button_t g_key_back;

#if BUTTON_COMBO_ENABLE
/* 组合按键实例 */
static Button_Combo_t g_combo_reset;
static Button_Combo_t g_combo_debug;
static Button_Combo_t g_combo_quick_exit;
#endif

/*============================================================================
 *                              硬件接口函数 (示例)
 *============================================================================*/

/**
 * @brief 模拟读取按键GPIO状态
 * @param user_data 用户数据指针，这里传入按键ID
 * @return uint8_t 按键电平状态 (0: 按下, 1: 释放)
 */
static uint8_t ReadKeyGpio(void* user_data)
{
    uint8_t key_id = (uint8_t) (uintptr_t) user_data;

    /* 这里应该根据key_id读取实际的GPIO状态 */
    /* 示例中返回模拟状态，实际使用时需要替换为真实的GPIO读取函数 */
    switch (key_id)
    {
        case KEY_UP:
            /* 读取UP按键GPIO状态 */
            // return HAL_GPIO_ReadPin(KEY_UP_GPIO_Port, KEY_UP_Pin);
            break;

        case KEY_DOWN:
            /* 读取DOWN按键GPIO状态 */
            // return HAL_GPIO_ReadPin(KEY_DOWN_GPIO_Port, KEY_DOWN_Pin);
            break;

        case KEY_LEFT:
            /* 读取LEFT按键GPIO状态 */
            // return HAL_GPIO_ReadPin(KEY_LEFT_GPIO_Port, KEY_LEFT_Pin);
            break;

        case KEY_RIGHT:
            /* 读取RIGHT按键GPIO状态 */
            // return HAL_GPIO_ReadPin(KEY_RIGHT_GPIO_Port, KEY_RIGHT_Pin);
            break;

        case KEY_SELECT:
            /* 读取SELECT按键GPIO状态 */
            // return HAL_GPIO_ReadPin(KEY_SELECT_GPIO_Port, KEY_SELECT_Pin);
            break;

        case KEY_BACK:
            /* 读取BACK按键GPIO状态 */
            // return HAL_GPIO_ReadPin(KEY_BACK_GPIO_Port, KEY_BACK_Pin);
            break;
    }

    return 1; /* 默认返回释放状态 */
}

/*============================================================================
 *                              事件回调函数
 *============================================================================*/

/**
 * @brief 单按键事件回调函数
 * @param btn 按键指针
 * @param event 按键事件
 */
static void ButtonEventCallback(Button_t* btn, Button_Event_t event)
{
    const char* btn_name   = btn->name ? btn->name : "Unknown";
    const char* event_name = Button_GetEventName(event);

    printf("[Button] %s: %s\n", btn_name, event_name);

    /* 根据按键ID和事件类型处理不同的业务逻辑 */
    switch (btn->id)
    {
        case KEY_UP:
            if (event == BUTTON_EVENT_CLICK)
            {
                printf("  -> 向上导航\n");
            }
            break;

        case KEY_DOWN:
            if (event == BUTTON_EVENT_CLICK)
            {
                printf("  -> 向下导航\n");
            }
            break;

        case KEY_LEFT:
            if (event == BUTTON_EVENT_CLICK)
            {
                printf("  -> 向左导航\n");
            }
            break;

        case KEY_RIGHT:
            if (event == BUTTON_EVENT_CLICK)
            {
                printf("  -> 向右导航\n");
            }
            break;

        case KEY_SELECT:
            if (event == BUTTON_EVENT_CLICK)
            {
                printf("  -> 确认选择\n");
            }
            else if (event == BUTTON_EVENT_LONG_PRESS_START)
            {
                printf("  -> 进入设置菜单\n");
            }
            break;

        case KEY_BACK:
            if (event == BUTTON_EVENT_CLICK)
            {
                printf("  -> 返回上级菜单\n");
            }
            break;
    }
}

#if BUTTON_COMBO_ENABLE
/**
 * @brief 组合按键事件回调函数
 * @param combo 组合按键指针
 * @param event 组合按键事件
 */
static void ComboEventCallback(Button_Combo_t* combo, Button_ComboEvent_t event)
{
    switch (combo->config.combo_id)
    {
        case COMBO_RESET:
            if (event == BUTTON_COMBO_EVENT_PRESS)
            {
                printf("[Combo] 系统重置组合键触发！正在重置...\n");
                /* 执行系统重置逻辑 */
            }
            else if (event == BUTTON_COMBO_EVENT_HOLD)
            {
                printf("[Combo] 系统重置组合键长按！强制重置！\n");
                /* 执行强制重置逻辑 */
            }
            break;

        case COMBO_DEBUG_MODE:
            if (event == BUTTON_COMBO_EVENT_PRESS)
            {
                printf("[Combo] 调试模式组合键触发！进入调试模式...\n");
                /* 进入调试模式 */
            }
            else if (event == BUTTON_COMBO_EVENT_RELEASE)
            {
                printf("[Combo] 调试模式组合键释放！退出调试模式\n");
                /* 退出调试模式 */
            }
            break;

        case COMBO_QUICK_EXIT:
            if (event == BUTTON_COMBO_EVENT_PRESS)
            {
                printf("[Combo] 快速退出组合键触发！\n");
                /* 执行快速退出逻辑 */
            }
            break;
    }
}
#endif

/*============================================================================
 *                              初始化函数
 *============================================================================*/

/**
 * @brief 初始化所有按键
 */
static void InitButtons(void)
{
    /* 初始化单个按键 */
    Button_Init(&g_key_up, KEY_UP, "UP", ReadKeyGpio, (void*) (uintptr_t) KEY_UP, 0);
    Button_Init(&g_key_down, KEY_DOWN, "DOWN", ReadKeyGpio, (void*) (uintptr_t) KEY_DOWN, 0);
    Button_Init(&g_key_left, KEY_LEFT, "LEFT", ReadKeyGpio, (void*) (uintptr_t) KEY_LEFT, 0);
    Button_Init(&g_key_right, KEY_RIGHT, "RIGHT", ReadKeyGpio, (void*) (uintptr_t) KEY_RIGHT, 0);
    Button_Init(&g_key_select, KEY_SELECT, "SELECT", ReadKeyGpio, (void*) (uintptr_t) KEY_SELECT, 0);
    Button_Init(&g_key_back, KEY_BACK, "BACK", ReadKeyGpio, (void*) (uintptr_t) KEY_BACK, 0);

    /* 注册按键回调函数 */
    Button_RegisterCallback(&g_key_up, ButtonEventCallback);
    Button_RegisterCallback(&g_key_down, ButtonEventCallback);
    Button_RegisterCallback(&g_key_left, ButtonEventCallback);
    Button_RegisterCallback(&g_key_right, ButtonEventCallback);
    Button_RegisterCallback(&g_key_select, ButtonEventCallback);
    Button_RegisterCallback(&g_key_back, ButtonEventCallback);

    /* 启动按键扫描 */
    Button_Start(&g_key_up);
    Button_Start(&g_key_down);
    Button_Start(&g_key_left);
    Button_Start(&g_key_right);
    Button_Start(&g_key_select);
    Button_Start(&g_key_back);

    printf("单按键初始化完成，已注册 %d 个按键\n", Button_GetCount());
}

#if BUTTON_COMBO_ENABLE
/**
 * @brief 初始化组合按键
 */
static void InitComboKeys(void)
{
    /* 配置重置组合键 (UP + DOWN + SELECT) */
    Button_ComboConfig_t reset_config = {
        .combo_id     = COMBO_RESET,
        .button_ids   = {KEY_UP, KEY_DOWN, KEY_SELECT},
        .button_count = 3,
        .timeout_ms   = 1000, /* 1秒超时 */
        .hold_ms      = 3000, /* 长按3秒触发 */
        .callback     = ComboEventCallback
    };
    Button_ComboInit(&g_combo_reset, &reset_config);
    Button_ComboStart(&g_combo_reset);

    /* 配置调试模式组合键 (LEFT + RIGHT + BACK) */
    Button_ComboConfig_t debug_config = {
        .combo_id     = COMBO_DEBUG_MODE,
        .button_ids   = {KEY_LEFT, KEY_RIGHT, KEY_BACK},
        .button_count = 3,
        .timeout_ms   = 800, /* 0.8秒超时 */
        .hold_ms      = 2000, /* 长按2秒触发 */
        .callback     = ComboEventCallback
    };
    Button_ComboInit(&g_combo_debug, &debug_config);
    Button_ComboStart(&g_combo_debug);

    /* 配置快速退出组合键 (UP + SELECT) */
    Button_ComboConfig_t quick_exit_config = {
        .combo_id     = COMBO_QUICK_EXIT,
        .button_ids   = {KEY_UP, KEY_SELECT},
        .button_count = 2,
        .timeout_ms   = 500, /* 0.5秒超时 */
        .hold_ms      = 0, /* 不支持长按 */
        .callback     = ComboEventCallback
    };
    Button_ComboInit(&g_combo_quick_exit, &quick_exit_config);
    Button_ComboStart(&g_combo_quick_exit);

    printf("组合按键初始化完成，已注册 %d 个组合按键\n", Button_ComboGetCount());
    printf("组合按键列表:\n");
    printf("  1. UP + DOWN + SELECT = 系统重置\n");
    printf("  2. LEFT + RIGHT + BACK = 调试模式\n");
    printf("  3. UP + SELECT = 快速退出\n");
}
#endif

/*============================================================================
 *                              主函数示例
 *============================================================================*/

/**
 * @brief 按键系统示例主函数
 */
void ButtonComboExample(void)
{
    printf("\n=== 按键和组合按键示例程序 ===\n");

    /* 初始化单按键 */
    InitButtons();

    /* 初始化组合按键 */
#if BUTTON_COMBO_ENABLE
    InitComboKeys();
#else
    printf("组合按键功能未启用\n");
#endif

    printf("\n开始按键扫描循环...\n");
    printf("请测试以下功能:\n");
    printf("- 单按键：UP/DOWN/LEFT/RIGHT/SELECT/BACK\n");
    printf("- SELECT长按：进入设置菜单\n");
#if BUTTON_COMBO_ENABLE
    printf("- UP+DOWN+SELECT：系统重置\n");
    printf("- LEFT+RIGHT+BACK：调试模式\n");
    printf("- UP+SELECT：快速退出\n");
#endif
    printf("\n");

    /* 主循环 - 模拟10ms周期扫描 */
    uint32_t tick_count = 0;
    while (1)
    {
        /* 更新时间戳 */
#if BUTTON_EVENT_BUFFER_ENABLE
        Button_SetTimestamp(tick_count * BUTTON_SCAN_PERIOD_MS);
#endif

        /* 执行按键扫描 */
        Button_Tick();

        /* 处理事件缓冲区 (如果启用) */
#if BUTTON_EVENT_BUFFER_ENABLE
        Button_EventRecord_t record;
        while (Button_EventBuffer_Get(&record) == BUTTON_OK)
        {
            printf("[EventBuffer] 按键%d, 事件:%s, 连击:%d, 时间:%lu\n",
                   record.button->id,
                   Button_GetEventName(record.event),
                   record.click_cnt,
                   record.timestamp);
        }
#endif

        /* 模拟延时 */
        // HAL_Delay(BUTTON_SCAN_PERIOD_MS);  // 实际项目中的延时

        tick_count++;

        /* 示例程序运行一段时间后退出 */
        if (tick_count > 10000)  // 运行100秒后退出
        {
            break;
        }
    }

    printf("\n=== 按键示例程序结束 ===\n");
}
