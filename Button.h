/**
 *
 * @file Button.h
 * @author liu (lbq08@foxmail.com)
 * @brief  按键驱动框架头文件
 * @note
 * @date   2025-12-10
 * @copyright Copyright (c) 2025 liu
 * For study and research only
 */
#ifndef __BUTTON_H
#define __BUTTON_H

#ifdef __cplusplus
extern "C"
{
#endif

#include <stddef.h>
#include <stdint.h>

    /*============================================================================
     *                              配置宏定义
     *============================================================================*/

#define BUTTON_SCAN_PERIOD_MS       10   /* 按键扫描周期(ms)，需要与实际调用 Button_Tick() 的周期一致 */
#define BUTTON_DEBOUNCE_TIME_MS     20   /* 消抖时间(ms) */
#define BUTTON_LONG_PRESS_TIME_MS   1000 /* 长按触发时间(ms) */
#define BUTTON_LONG_PRESS_HOLD_MS   100  /* 长按持续触发间隔(ms) */
#define BUTTON_DOUBLE_CLICK_TIME_MS 300  /* 双击间隔时间(ms) */
#define BUTTON_CLICK_MAX_COUNT      10   /* 连击最大计数 */
#define BUTTON_ACTIVE_LEVEL         0    /* 按键按下时的电平 (1: 高电平有效, 0: 低电平有效) */
#define BUTTON_EVENT_BUFFER_SIZE    16   /* 事件缓冲区大小 */
#define BUTTON_EVENT_BUFFER_ENABLE  1    /* 是否启用事件缓冲区 (1: 启用, 0: 禁用)  */

/* 组合按键配置 */
#define BUTTON_COMBO_ENABLE     1    /* 是否启用组合按键功能 (1: 启用, 0: 禁用) */
#define BUTTON_COMBO_MAX_KEYS   4    /* 组合按键最大按键数量 */
#define BUTTON_COMBO_TIMEOUT_MS 1000 /* 组合按键检测超时时间(ms) */
/*============================================================================
 *                              调试宏定义
 *============================================================================*/
#define BUTTON_DEBUG_ENABLE  0 /* 是否启用调试信息输出 (1: 启用, 0: 禁用) */
#define BUTTON_DEBUG_LEVEL   1 /* 调试信息输出级别 (0: 错误, 1: 信息, 2: 调试)  */
#define BUTTON_DEBUG_TAG     "BUTTON"
#define BUTTON_ASSERT_ENABLE 1 /* 是否启用断言检查 (1: 启用, 0: 禁用) */

#if BUTTON_DEBUG_ENABLE && !defined(BUTTON_DEBUG_PRINT) && !defined(LOG_PRINT)
    #include <stdio.h>
    #define BUTTON_DEBUG_PRINT(fmt, ...) printf("[" BUTTON_DEBUG_TAG "] " fmt, ##__VA_ARGS__)
#else
    #define BUTTON_DEBUG_PRINT(fmt, ...)                                                                               \
        do                                                                                                             \
        {                                                                                                              \
        }                                                                                                              \
        while (0)
#endif

#if BUTTON_ASSERT_ENABLE && !defined(BUTTON_ASSERT) && !defined(LOG_PRINT)
    #include <assert.h>
    #define BUTTON_ASSERT(expr) assert(expr)
#else
    #define BUTTON_ASSERT(expr)                                                                                        \
        do                                                                                                             \
        {                                                                                                              \
        }                                                                                                              \
        while (0)
#endif

    /*============================================================================
     *                              类型定义
     *============================================================================*/

    /* 按键状态返回值 */
    typedef enum
    {
        BUTTON_OK    = 0,
        BUTTON_ERROR = -1,
    } Button_Status_t;

    /* 按键事件类型 */
    typedef enum
    {
        BUTTON_EVENT_NONE = 0,         /* 无事件 */
        BUTTON_EVENT_PRESS,            /* 按下事件 */
        BUTTON_EVENT_RELEASE,          /* 释放事件 */
        BUTTON_EVENT_CLICK,            /* 单击事件 */
        BUTTON_EVENT_DOUBLE_CLICK,     /* 双击事件 */
        BUTTON_EVENT_MULTI_CLICK,      /* 多击事件 */
        BUTTON_EVENT_LONG_PRESS_START, /* 长按开始事件 */
        BUTTON_EVENT_LONG_PRESS_HOLD,  /* 长按持续事件 */
        BUTTON_EVENT_LONG_PRESS_END,   /* 长按结束事件 */
        BUTTON_EVENT_MAX               /* 事件数量 */
    } Button_Event_t;

#if BUTTON_COMBO_ENABLE
    /* 组合按键事件类型 */
    typedef enum
    {
        BUTTON_COMBO_EVENT_NONE = 0, /* 无事件 */
        BUTTON_COMBO_EVENT_PRESS,    /* 组合按键按下 */
        BUTTON_COMBO_EVENT_RELEASE,  /* 组合按键释放 */
        BUTTON_COMBO_EVENT_HOLD,     /* 组合按键长按 */
        BUTTON_COMBO_EVENT_MAX       /* 组合事件数量 */
    } Button_ComboEvent_t;

    /* 组合按键状态 */
    typedef enum
    {
        BUTTON_COMBO_STATE_IDLE = 0,  /* 空闲状态 */
        BUTTON_COMBO_STATE_DETECTING, /* 检测状态 */
        BUTTON_COMBO_STATE_ACTIVE,    /* 激活状态 */
    } Button_ComboState_t;
#endif

/* 事件掩码定义(用于事件过滤器) */
#define BUTTON_EVENT_MASK_NONE             (0)
#define BUTTON_EVENT_MASK_PRESS            (1 << BUTTON_EVENT_PRESS)             //  按下事件
#define BUTTON_EVENT_MASK_RELEASE          (1 << BUTTON_EVENT_RELEASE)           //  释放事件
#define BUTTON_EVENT_MASK_CLICK            (1 << BUTTON_EVENT_CLICK)             //  单击事件
#define BUTTON_EVENT_MASK_DOUBLE_CLICK     (1 << BUTTON_EVENT_DOUBLE_CLICK)      //  双击事件
#define BUTTON_EVENT_MASK_MULTI_CLICK      (1 << BUTTON_EVENT_MULTI_CLICK)       //  多击事件
#define BUTTON_EVENT_MASK_LONG_PRESS_START (1 << BUTTON_EVENT_LONG_PRESS_START)  //  长按开始事件
#define BUTTON_EVENT_MASK_LONG_PRESS_HOLD  (1 << BUTTON_EVENT_LONG_PRESS_HOLD)   //  长按持续事件
#define BUTTON_EVENT_MASK_LONG_PRESS_END   (1 << BUTTON_EVENT_LONG_PRESS_END)    //  长按结束事件
#define BUTTON_EVENT_MASK_ALL              (0xFF)                                /* 所有事件 */

    /* 按键状态机状态 */
    typedef enum
    {
        BUTTON_STATE_IDLE = 0,    /* 空闲状态 */
        BUTTON_STATE_DEBOUNCE,    /* 消抖状态 */
        BUTTON_STATE_PRESSED,     /* 按下状态 */
        BUTTON_STATE_WAIT_DOUBLE, /* 等待双击状态 */
        BUTTON_STATE_LONG_PRESS,  /* 长按状态 */
    } Button_State_t;

    /* 前向声明 */
    struct Button;
#if BUTTON_COMBO_ENABLE
    struct Button_Combo;
#endif

    /* 按键读取函数类型 */
    typedef uint8_t (*Button_ReadPin_t)(void* user_data);

    /* 按键事件回调函数类型 */
    typedef void (*Button_EventCallback_t)(struct Button* btn, Button_Event_t event);

#if BUTTON_COMBO_ENABLE
    /* 组合按键事件回调函数类型 */
    typedef void (*Button_ComboEventCallback_t)(struct Button_Combo* combo, Button_ComboEvent_t event);
#endif

    /* 按键时间配置结构体 */
    typedef struct
    {
        uint16_t debounce_ms;        /* 消抖时间(ms) */
        uint16_t long_press_ms;      /* 长按触发时间(ms) */
        uint16_t long_press_hold_ms; /* 长按持续触发间隔(ms) */
        uint16_t double_click_ms;    /* 双击间隔时间(ms) */
    } Button_Config_t;

#if BUTTON_EVENT_BUFFER_ENABLE

    /* 事件记录结构体 */
    typedef struct
    {
        struct Button* button;    /* 按键指针 */
        Button_Event_t event;     /* 事件类型 */
        uint8_t        click_cnt; /* 连击次数(多击事件时有效) */
        uint32_t       timestamp; /* 时间戳(ms) */
    } Button_EventRecord_t;

    /* 事件缓冲区结构体 */
    typedef struct
    {
        Button_EventRecord_t buffer[BUTTON_EVENT_BUFFER_SIZE]; /* 缓冲区 */
        uint8_t              head;                             /* 读指针 */
        uint8_t              tail;                             /* 写指针 */
        uint8_t              count;                            /* 当前事件数量 */
        uint8_t              overflow_cnt;                     /* 溢出计数 */
    } Button_EventBuffer_t;

#endif

#if BUTTON_COMBO_ENABLE
    /* 组合按键配置结构体 */
    typedef struct
    {
        uint8_t                     combo_id;                          /* 组合按键ID */
        uint8_t                     button_ids[BUTTON_COMBO_MAX_KEYS]; /* 参与组合的按键ID数组 */
        uint8_t                     button_count;                      /* 参与组合的按键数量 */
        uint16_t                    timeout_ms;                        /* 组合按键超时时间 */
        uint16_t                    hold_ms;                           /* 组合按键长按时间 */
        Button_ComboEventCallback_t callback;                          /* 组合按键回调 */
    } Button_ComboConfig_t;

    /* 组合按键运行时状态结构体 */
    typedef struct Button_Combo
    {
        Button_ComboConfig_t config;         /* 配置信息 */
        uint8_t              pressed_mask;   /* 已按下的按键掩码 */
        uint8_t              target_mask;    /* 目标按键掩码 */
        uint8_t              timeout_cnt;    /* 超时计数器 */
        uint8_t              hold_cnt;       /* 长按计数器 */
        Button_ComboState_t  state;          /* 组合按键状态 */
        uint8_t              hold_triggered; /* 长按触发标志 */
        struct Button_Combo* next;           /* 链表指针 */
    } Button_Combo_t;
#endif

    /* 按键结构体 */
    typedef struct Button
    {
        /* 用户配置 */
        uint8_t                id;        /* 按键唯一ID */
        const char*            name;      /* 按键名称 */
        Button_ReadPin_t       read_pin;  /* 读取引脚函数 */
        void*                  user_data; /* 用户数据指针 */
        Button_EventCallback_t callback;  /* 事件回调函数 */
        Button_Config_t        config;    /* 时间配置 */

        /* 状态和标志位*/
        union
        {
            struct
            {
                uint8_t active_level    : 1; /* 按下时的有效电平 */
                uint8_t current_level   : 1; /* 当前电平 */
                uint8_t last_level      : 1; /* 上次电平 */
                uint8_t is_pressed      : 1; /* 按键是否处于按下状态 */
                uint8_t long_press_flag : 1; /* 长按标志 */
                uint8_t startup_skip    : 1; /* 启动稳定期跳过标志 */
                uint8_t reserved        : 2; /* 保留位 */
            };
            uint8_t flags_byte; /* 整体访问 */
        };

        Button_State_t state;      /* 状态机状态 */
        Button_Event_t last_event; /* 上次事件 */

        uint8_t event_mask; /* 事件过滤掩码 */
        uint8_t click_cnt;  /* 连击计数 */

        /* 计数器联合体*/
        union
        {
            uint8_t debounce_cnt;    /* 消抖计数器 */
            uint8_t press_cnt;       /* 按下计数器 */
            uint8_t long_press_cnt;  /* 长按计数器 */
            uint8_t wait_double_cnt; /* 等待双击计数器 */
        } counter;

        /* 链表节点 */
        struct Button* next; /* 下一个按键节点 */
    } Button_t;

    /*============================================================================
     *                              函数声明
     *============================================================================*/

    /**
     * @brief   初始化按键(使用默认时间配置)
     * @param   btn         按键结构体指针
     * @param   id          按键唯一ID
     * @param   name        按键名称
     * @param   read_pin    读取引脚电平函数
     * @param   user_data   用户数据指针(可为NULL)
     * @param   active_level 按下时的有效电平(0或1)
     * @return  Button_Status_t :状态码
     */
    Button_Status_t Button_Init(Button_t* btn, uint8_t id, const char* name, Button_ReadPin_t read_pin, void* user_data,
                                uint8_t active_level);

    /**
     * @brief   初始化按键(使用自定义时间配置)
     * @param   btn         按键结构体指针
     * @param   id          按键唯一ID
     * @param   name        按键名称
     * @param   read_pin    读取引脚电平函数
     * @param   user_data   用户数据指针(可为NULL)
     * @param   active_level 按下时的有效电平(0或1)
     * @param   config      时间配置指针(可为NULL使用默认值)
     * @return  Button_Status_t :状态码
     */
    Button_Status_t Button_InitEx(Button_t* btn, uint8_t id, const char* name, Button_ReadPin_t read_pin,
                                  void* user_data, uint8_t active_level, const Button_Config_t* config);

    /**
     * @brief   设置事件过滤器
     * @param   btn         按键结构体指针
     * @param   event_mask  事件掩码(使用BUTTON_EVENT_MASK_xxx组合)
     * @return  Button_Status_t :状态码
     */
    Button_Status_t Button_SetEventFilter(Button_t* btn, uint8_t event_mask);

    /**
     * @brief   获取按键ID
     * @param   btn         按键结构体指针
     * @return  按键ID
     */
    uint8_t Button_GetID(Button_t* btn);

    /**
     * @brief   通过ID查找按键
     * @param   id          按键ID
     * @return  按键指针, NULL表示未找到
     */
    Button_t* Button_FindByID(uint8_t id);

    /**
     * @brief   设置按键时间配置
     * @param   btn         按键结构体指针
     * @param   config      时间配置指针
     * @return  Button_Status_t :状态码
     */
    Button_Status_t Button_SetConfig(Button_t* btn, const Button_Config_t* config);

    /**
     * @brief   获取默认时间配置
     * @param   config      时间配置指针(输出)
     */
    void Button_GetDefaultConfig(Button_Config_t* config);

    /**
     * @brief   注册按键事件回调函数
     * @param   btn         按键结构体指针
     * @param   callback    回调函数
     * @return  Button_Status_t :状态码
     */
    Button_Status_t Button_RegisterCallback(Button_t* btn, Button_EventCallback_t callback);

    /**
     * @brief   启动按键(添加到扫描链表)
     * @param   btn         按键结构体指针
     * @return  Button_Status_t :状态码
     */
    Button_Status_t Button_Start(Button_t* btn);

    /**
     * @brief   停止按键(从扫描链表移除)
     * @param   btn         按键结构体指针
     * @return  Button_Status_t :状态码
     */
    Button_Status_t Button_Stop(Button_t* btn);

    /**
     * @brief   按键周期扫描处理(需要周期性调用，如在定时器中断中)
     * @note    调用周期应与 BUTTON_SCAN_PERIOD_MS 一致
     */
    void Button_Tick(void);

    /**
     * @brief   获取按键当前状态
     * @param   btn         按键结构体指针
     * @return  1: 按下, 0: 释放
     */
    uint8_t Button_IsPressed(Button_t* btn);

    /**
     * @brief   获取按键连击次数
     * @param   btn         按键结构体指针
     * @return  连击次数
     */
    uint8_t Button_GetClickCount(Button_t* btn);

    /**
     * @brief   获取按键上次事件
     * @param   btn         按键结构体指针
     * @return  上次触发的事件类型
     */
    Button_Event_t Button_GetLastEvent(Button_t* btn);

    /**
     * @brief   获取事件名称字符串
     * @param   event       事件类型
     * @return  事件名称字符串
     */
    const char* Button_GetEventName(Button_Event_t event);

    /**
     * @brief   获取已注册的按键数量
     * @return  按键数量
     */
    uint8_t Button_GetCount(void);

#if BUTTON_COMBO_ENABLE

    /*============================================================================
     *                          组合按键函数声明
     *============================================================================*/

    /**
     * @brief   初始化组合按键
     * @param   combo       组合按键结构体指针
     * @param   config      组合按键配置指针
     * @return  Button_Status_t :状态码
     */
    Button_Status_t Button_ComboInit(Button_Combo_t* combo, const Button_ComboConfig_t* config);

    /**
     * @brief   启动组合按键(添加到检测链表)
     * @param   combo       组合按键结构体指针
     * @return  Button_Status_t :状态码
     */
    Button_Status_t Button_ComboStart(Button_Combo_t* combo);

    /**
     * @brief   停止组合按键(从检测链表移除)
     * @param   combo       组合按键结构体指针
     * @return  Button_Status_t :状态码
     */
    Button_Status_t Button_ComboStop(Button_Combo_t* combo);

    /**
     * @brief   注册组合按键事件回调函数
     * @param   combo       组合按键结构体指针
     * @param   callback    回调函数
     * @return  Button_Status_t :状态码
     */
    Button_Status_t Button_ComboRegisterCallback(Button_Combo_t* combo, Button_ComboEventCallback_t callback);

    /**
     * @brief   获取已注册的组合按键数量
     * @return  组合按键数量
     */
    uint8_t Button_ComboGetCount(void);

#endif /* BUTTON_COMBO_ENABLE */

#if BUTTON_EVENT_BUFFER_ENABLE

    /*============================================================================
     *                          事件缓冲区函数声明
     *============================================================================*/

    /**
     * @brief   初始化事件缓冲区
     */
    void Button_EventBuffer_Init(void);

    /**
     * @brief   从缓冲区获取一个事件(取出后删除)
     * @param   record      事件记录指针(输出)
     * @return  Button_Status_t :状态码
     */
    Button_Status_t Button_EventBuffer_Get(Button_EventRecord_t* record);

    /**
     * @brief   查看缓冲区中的事件(不删除)
     * @param   record      事件记录指针(输出)
     * @return  Button_Status_t :状态码
     */
    Button_Status_t Button_EventBuffer_Peek(Button_EventRecord_t* record);

    /**
     * @brief   获取缓冲区中的事件数量
     * @return  事件数量
     */
    uint8_t Button_EventBuffer_GetCount(void);

    /**
     * @brief   检查缓冲区是否为空
     * @return  Button_Status_t :1表示为空，0表示非空
     */
    Button_Status_t Button_EventBuffer_IsEmpty(void);

    /**
     * @brief   检查缓冲区是否已满
     * @return  Button_Status_t :1表示已满，0表示未满
     */
    Button_Status_t Button_EventBuffer_IsFull(void);

    /**
     * @brief   清空事件缓冲区
     */
    void Button_EventBuffer_Clear(void);

    /**
     * @brief   获取缓冲区溢出次数
     * @return  溢出次数
     */
    uint8_t Button_EventBuffer_GetOverflowCount(void);

    /**
     * @brief   设置系统时间戳(需要用户周期调用以更新时间)
     * @param   ms          当前时间戳(ms)
     */
    void Button_SetTimestamp(uint32_t ms);

    /**
     * @brief   获取当前时间戳
     * @return  当前时间戳(ms)
     */
    uint32_t Button_GetTimestamp(void);

#endif /* BUTTON_EVENT_BUFFER_ENABLE */

#ifdef __cplusplus
}
#endif

#endif /* __BUTTON_H */
