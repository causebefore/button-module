/**
 *
 * @file Button.c
 * @author liu (lbq08@foxmail.com)
 * @brief 按键驱动框架源文件
 * @note
 * @date 2025-12-10
 *
 * @copyright Copyright (c) 2025 liu
 * For study and research only
 */

#include "button.h"

/*============================================================================
 *                              私有变量
 *============================================================================*/

static Button_t *s_button_head  = NULL; /* 按键链表头指针 */
static uint8_t   s_button_count = 0;    /* 已注册的按键数量 */

#if BUTTON_COMBO_ENABLE
static Button_Combo_t *s_combo_head  = NULL; /* 组合按键链表头指针 */
static uint8_t         s_combo_count = 0;    /* 已注册的组合按键数量 */
#endif

#if BUTTON_EVENT_BUFFER_ENABLE
static Button_EventBuffer_t s_event_buffer;     /* 事件缓冲区 */
static uint32_t             s_timestamp_ms = 0; /* 系统时间戳 */
#endif

/*============================================================================
 *                              私有宏定义
 *============================================================================*/

#define MS_TO_TICKS(ms)                ((ms) / BUTTON_SCAN_PERIOD_MS)                /* 时间转换为扫描次数 */
#define GET_DEBOUNCE_TICKS(btn)        MS_TO_TICKS((btn)->config.debounce_ms)        /* 获取按键的消抖扫描次数 */
#define GET_LONG_PRESS_TICKS(btn)      MS_TO_TICKS((btn)->config.long_press_ms)      /* 获取按键的长按扫描次数 */
#define GET_LONG_PRESS_HOLD_TICKS(btn) MS_TO_TICKS((btn)->config.long_press_hold_ms) /* 获取按键的长按持续扫描次数 */
#define GET_DOUBLE_CLICK_TICKS(btn)    MS_TO_TICKS((btn)->config.double_click_ms)    /* 获取按键的双击间隔扫描次数 */

#if BUTTON_COMBO_ENABLE
#define GET_COMBO_TIMEOUT_TICKS(combo) MS_TO_TICKS((combo)->config.timeout_ms) /* 获取组合按键超时扫描次数 */
#define GET_COMBO_HOLD_TICKS(combo)    MS_TO_TICKS((combo)->config.hold_ms)    /* 获取组合按键长按扫描次数 */
#endif

/*============================================================================
 *                              事件名称表
 *============================================================================*/

static const char *s_event_names[] = {
    "NONE",
    "PRESS",
    "RELEASE",
    "CLICK",
    "DOUBLE_CLICK",
    "MULTI_CLICK",
    "LONG_PRESS_START",
    "LONG_PRESS_HOLD",
    "LONG_PRESS_END",
};

/*============================================================================
 *                              私有函数
 *============================================================================*/

#if BUTTON_COMBO_ENABLE
static void    Button_ComboProcess(void);
static void    Button_ComboCheck(Button_Combo_t *combo);
static uint8_t Button_ComboGetPressedMask(Button_Combo_t *combo);
static void    Button_ComboNotify(uint8_t button_id, Button_Event_t event);
static uint8_t Button_ComboFindButtonIndex(Button_Combo_t *combo, uint8_t button_id);
#endif

#if BUTTON_EVENT_BUFFER_ENABLE // 事件缓冲区启用宏定义
/**
 * @brief
 *
 * @param[in] btn  :按键指针
 * @param[in] event  :事件类型
 *
 */
static void Button_EventBuffer_Put(Button_t *btn, Button_Event_t event)
{
    if (btn == NULL)
    {
        BUTTON_DEBUG_PRINT("Invalid button pointer when putting event %s\n", Button_GetEventName(event));
        return;
    }
    if (event >= BUTTON_EVENT_MAX)
    {
        BUTTON_DEBUG_PRINT("Invalid event type %d for button ID %d\n", event, btn->id);
        return;
    }

    if (s_event_buffer.count >= BUTTON_EVENT_BUFFER_SIZE)
    {
        /* 缓冲区已满，溢出计数+1 */
        BUTTON_DEBUG_PRINT("Event buffer overflow when putting event %s for button ID %d\n",
                           Button_GetEventName(event),
                           btn->id);
        s_event_buffer.overflow_cnt++;
        return;
    }

    /* 写入事件 */
    s_event_buffer.buffer[s_event_buffer.tail].button    = btn;
    s_event_buffer.buffer[s_event_buffer.tail].event     = event;
    s_event_buffer.buffer[s_event_buffer.tail].click_cnt = btn->click_cnt;
    s_event_buffer.buffer[s_event_buffer.tail].timestamp = s_timestamp_ms;

    /* 更新尾指针 */
    s_event_buffer.tail = (s_event_buffer.tail + 1) % BUTTON_EVENT_BUFFER_SIZE;
    s_event_buffer.count++;
}
#endif /* BUTTON_EVENT_BUFFER_ENABLE */

/**
 * @brief 按键事件触发处理函数
 *
 * @param[in] btn  :按键指针
 * @param[in] event  :事件类型
 *
 */
static void Button_TriggerEvent(Button_t *btn, Button_Event_t event)
{
    if (btn == NULL)
    {
        BUTTON_DEBUG_PRINT("Invalid button pointer when putting event %s\n", Button_GetEventName(event));
        return;
    }
    if (event >= BUTTON_EVENT_MAX)
    {
        BUTTON_DEBUG_PRINT("Invalid event type %d for button ID %d\n", event, btn->id);
        return;
    }
    btn->last_event = event;

    /* 检查事件过滤器 */
    if ((btn->event_mask & (1 << event)) == 0)
    {
        return; /* 事件被过滤 */
    }

#if BUTTON_EVENT_BUFFER_ENABLE
    /* 将事件加入缓冲区 */
    Button_EventBuffer_Put(btn, event);
#endif

#if BUTTON_COMBO_ENABLE
    /* 通知组合按键系统 */
    if (event == BUTTON_EVENT_PRESS || event == BUTTON_EVENT_RELEASE)
    {
        Button_ComboNotify(btn->id, event);
    }
#endif

    if (btn->callback != NULL)
    {
        btn->callback(btn, event);
    }
}

/**
 * @brief 读取按键电平
 *
 * @param[in] btn  :按键指针
 *
 * @return uint8_t  :当前电平
 */
static uint8_t Button_ReadLevel(Button_t *btn)
{
    if (btn->read_pin != NULL)
    {
        return btn->read_pin(btn->user_data);
    }
    return !btn->active_level; /* 默认返回非按下状态 */
}

/**
 * @brief 检查按键是否处于按下状态
 *
 * @param[in] btn  :按键指针
 *
 * @return uint8_t  :1表示按下，0表示未按下
 */
static uint8_t Button_IsActive(Button_t *btn)
{
    if (btn == NULL)
    {
        return 0;
    }
    return (btn->current_level == btn->active_level) ? 1 : 0;
}

/**
 * @brief 按键状态机处理函数
 *
 * @param[in] btn  :按键指针
 *
 */
static void Button_StateMachine(Button_t *btn)
{
    if (btn == NULL)
    {
        return;
    }
    /* 读取当前电平 */
    btn->current_level = Button_ReadLevel(btn);

    /* 启动稳定期：等待按键释放后才开始正常检测 */
    if (btn->startup_skip)
    {
        if (!Button_IsActive(btn))
        {
            btn->startup_skip = 0; /* 按键已释放，清除跳过标志 */
        }
        btn->last_level = btn->current_level;
        return; /* 跳过本次处理 */
    }

    switch (btn->state)
    {
        case BUTTON_STATE_IDLE:
            /* 空闲状态：检测按键按下 */
            if (Button_IsActive(btn))
            {
                btn->state                = BUTTON_STATE_DEBOUNCE;
                btn->counter.debounce_cnt = 0;
            }
            break;

        case BUTTON_STATE_DEBOUNCE:
            /* 消抖状态 */
            btn->counter.debounce_cnt++;
            if (btn->counter.debounce_cnt >= GET_DEBOUNCE_TICKS(btn))
            {
                if (Button_IsActive(btn))
                {
                    /* 确认按下 */
                    btn->is_pressed        = 1;
                    btn->counter.press_cnt = 0;
                    btn->long_press_flag   = 0;
                    btn->state             = BUTTON_STATE_PRESSED;
                    Button_TriggerEvent(btn, BUTTON_EVENT_PRESS);
                }
                else
                {
                    /* 抖动，返回空闲 */
                    btn->state = BUTTON_STATE_IDLE;
                }
            }
            break;

        case BUTTON_STATE_PRESSED:
            /* 按下状态：检测长按或释放 */
            if (Button_IsActive(btn))
            {
                btn->counter.press_cnt++;

                /* 检测长按 */
                if (btn->counter.press_cnt >= GET_LONG_PRESS_TICKS(btn))
                {
                    if (!btn->long_press_flag)
                    {
                        btn->long_press_flag        = 1;
                        btn->counter.long_press_cnt = 0;
                        btn->click_cnt              = 0; /* 长按清除连击计数 */
                        btn->state                  = BUTTON_STATE_LONG_PRESS;
                        Button_TriggerEvent(btn, BUTTON_EVENT_LONG_PRESS_START);
                    }
                }
            }
            else
            {
                /* 按键释放 */
                btn->is_pressed           = 0;
                btn->counter.debounce_cnt = 0;

                /* 短按释放，进入等待双击状态 */
                btn->click_cnt               = (btn->click_cnt + 1) > 255 ? 255 : (btn->click_cnt + 1);
                btn->counter.wait_double_cnt = 0;
                btn->state                   = BUTTON_STATE_WAIT_DOUBLE;
                Button_TriggerEvent(btn, BUTTON_EVENT_RELEASE);
            }
            break;

        case BUTTON_STATE_WAIT_DOUBLE:
            /* 等待双击状态 */
            btn->counter.wait_double_cnt++;

            if (Button_IsActive(btn))
            {
                /* 再次按下，进入消抖 */
                btn->state                = BUTTON_STATE_DEBOUNCE;
                btn->counter.debounce_cnt = 0;
            }
            else if (btn->counter.wait_double_cnt >= GET_DOUBLE_CLICK_TICKS(btn))
            {
                /* 超时，确定点击类型 */
                if (btn->click_cnt == 1)
                {
                    Button_TriggerEvent(btn, BUTTON_EVENT_CLICK);
                }
                else if (btn->click_cnt == 2)
                {
                    Button_TriggerEvent(btn, BUTTON_EVENT_DOUBLE_CLICK);
                }
                else if (btn->click_cnt > 2)
                {
                    Button_TriggerEvent(btn, BUTTON_EVENT_MULTI_CLICK);
                }
                btn->click_cnt = 0;
                btn->state     = BUTTON_STATE_IDLE;
            }
            break;

        case BUTTON_STATE_LONG_PRESS:
            /* 长按状态 */
            if (Button_IsActive(btn))
            {
                btn->counter.long_press_cnt++;

                /* 长按持续触发 */
                if (btn->counter.long_press_cnt >= GET_LONG_PRESS_HOLD_TICKS(btn))
                {
                    btn->counter.long_press_cnt = 0;
                    Button_TriggerEvent(btn, BUTTON_EVENT_LONG_PRESS_HOLD);
                }
            }
            else
            {
                /* 长按释放 */
                btn->is_pressed = 0;
                btn->state      = BUTTON_STATE_IDLE;
                Button_TriggerEvent(btn, BUTTON_EVENT_LONG_PRESS_END);
            }
            break;

        default:
            btn->state = BUTTON_STATE_IDLE;
            break;
    }

    /* 保存上次电平 */
    btn->last_level = btn->current_level;
}

/*============================================================================
 *                              公共函数
 *============================================================================*/

/**
 * @brief 获取默认按键时间配置
 *
 * @param[in] config  :时间配置指针(输出)
 *
 */
void Button_GetDefaultConfig(Button_Config_t *config)
{
    if (config != NULL)
    {
        config->debounce_ms        = BUTTON_DEBOUNCE_TIME_MS;
        config->long_press_ms      = BUTTON_LONG_PRESS_TIME_MS;
        config->long_press_hold_ms = BUTTON_LONG_PRESS_HOLD_MS;
        config->double_click_ms    = BUTTON_DOUBLE_CLICK_TIME_MS;
    }
    else
    {
        BUTTON_DEBUG_PRINT("Invalid config pointer in Button_GetDefaultConfig\n");
    }
}

/**
 * @brief 初始化按键(使用自定义时间配置)
 *
 * @param[in] btn  :按键指针
 * @param[in] id  :按键唯一ID
 * @param[in] name  :按键名称，字符串数组
 * @param[in] read_pin  :读取引脚电平的函数指针
 * @param[in] user_data  :用户数据指针，传递给read_pin函数
 * @param[in] active_level  :按键有效电平
 * @param[in] config  :时间配置指针(可为NULL使用默认值)
 *
 * @return Button_Status_t :状态码
 */
Button_Status_t Button_InitEx(Button_t              *btn,
                              uint8_t                id,
                              const char            *name,
                              Button_ReadPin_t       read_pin,
                              void                  *user_data,
                              uint8_t                active_level,
                              const Button_Config_t *config)
{
    if (btn == NULL || read_pin == NULL)
    {
        BUTTON_DEBUG_PRINT("Invalid button pointer or read_pin function in Button_InitEx\n");
        return BUTTON_ERROR;
    }

#if BUTTON_EVENT_BUFFER_ENABLE
    /* 初始化事件缓冲区 */
    Button_EventBuffer_Init();
#endif

    /* 初始化配置 */
    btn->id           = id;
    btn->name         = name;
    btn->read_pin     = read_pin;
    btn->user_data    = user_data;
    btn->active_level = active_level;
    btn->callback     = NULL;
    btn->event_mask   = BUTTON_EVENT_MASK_ALL; /* 默认响应所有事件 */

    /* 初始化时间配置 */
    if (config != NULL)
    {
        btn->config = *config;
    }
    else
    {
        Button_GetDefaultConfig(&btn->config);
    }

    /* 初始化状态 */
    btn->state = BUTTON_STATE_IDLE;
    /* 读取实际引脚电平作为初始状态，避免上电误触发 */
    btn->current_level        = btn->read_pin(btn->user_data);
    btn->last_level           = btn->current_level;
    btn->counter.debounce_cnt = 0; /* 联合体初始化为0即可 */
    btn->click_cnt            = 0;
    btn->is_pressed           = 0;
    btn->long_press_flag      = 0;
    /* 如果初始化时检测到是按下状态，设置启动跳过标志 */
    btn->startup_skip = (btn->current_level == btn->active_level) ? 1 : 0;
    btn->last_event   = BUTTON_EVENT_NONE;
    btn->next         = NULL;

    return BUTTON_OK;
}

/**
 * @brief 初始化按键(使用默认时间配置)
 *
 * @param[in] btn  :按键指针
 * @param[in] id  :按键唯一ID
 * @param[in] name  :按键名称，字符串数组
 * @param[in] read_pin  :读取引脚电平的函数指针
 * @param[in] user_data  :用户数据指针，传递给read_pin函数
 * @param[in] active_level  :按键有效电平
 *
 * @return Button_Status_t :状态码
 */
Button_Status_t Button_Init(Button_t        *btn,
                            uint8_t          id,
                            const char      *name,
                            Button_ReadPin_t read_pin,
                            void            *user_data,
                            uint8_t          active_level)
{
    return Button_InitEx(btn, id, name, read_pin, user_data, active_level, NULL);
}

/**
 * @brief   设置事件过滤器
 *
 * @param[in] btn  :按键指针
 * @param[in] event_mask  :事件掩码(使用BUTTON_EVENT_MASK_xxx组合)
 *
 * @return Button_Status_t :状态码
 */
Button_Status_t Button_SetEventFilter(Button_t *btn, uint8_t event_mask)
{
    if (btn == NULL)
    {
        return BUTTON_ERROR;
    }

    btn->event_mask = event_mask;
    return BUTTON_OK;
}

/**
 * @brief   获取按键的唯一ID
 *
 * @param[in] btn  :按键指针
 *
 * @return uint8_t  :按键ID
 */
uint8_t Button_GetID(Button_t *btn)
{
    if (btn == NULL)
    {
        return 0xFF;
    }
    return btn->id;
}

/**
 * @brief   通过ID查找按键
 *
 * @param[in] id  :按键唯一ID
 *
 * @return  按键指针，未找到返回NULL
 */
Button_t *Button_FindByID(uint8_t id)
{
    Button_t *node = s_button_head;

    while (node != NULL)
    {
        if (node->id == id)
        {
            return node;
        }
        node = node->next;
    }

    return NULL;
}

/**
 * @brief   设置按键时间配置
 *
 * @param[in] btn  :按键指针
 * @param[in] config  :时间配置指针
 *
 * @return Button_Status_t :状态码
 */
Button_Status_t Button_SetConfig(Button_t *btn, const Button_Config_t *config)
{
    if (btn == NULL || config == NULL)
    {
        return BUTTON_ERROR;
    }

    btn->config = *config;
    return BUTTON_OK;
}

/**
 * @brief   注册按键事件回调函数
 *
 * @param[in] btn  :按键指针
 * @param[in] callback  :回调函数指针
 *
 * @return 0: 成功, -1: 失败
 */
Button_Status_t Button_RegisterCallback(Button_t *btn, Button_EventCallback_t callback)
{
    if (btn == NULL)
    {
        return BUTTON_ERROR;
    }
    if (callback == NULL)
    {
        return BUTTON_ERROR;
    }

    btn->callback = callback;
    return BUTTON_OK;
}

/**
 * @brief   启动按键(添加到扫描链表)
 *
 * @param[in] btn  :按键指针
 *
 * @return Button_Status_t :状态码
 */
Button_Status_t Button_Start(Button_t *btn)
{
    Button_t *node;

    if (btn == NULL)
    {
        return BUTTON_ERROR;
    }

    /* 检查是否已经在链表中 */
    node = s_button_head;
    while (node != NULL)
    {
        if (node == btn)
        {
            return BUTTON_OK; /* 已存在 */
        }
        node = node->next;
    }

    /* 添加到链表头部 */
    btn->next     = s_button_head;
    s_button_head = btn;
    s_button_count++;

    return BUTTON_OK;
}
/**
 * @brief   停止按键(从扫描链表移除)
 *
 * @param[in] btn  :按键指针
 *
 * @return Button_Status_t :状态码
 */
Button_Status_t Button_Stop(Button_t *btn)
{
    Button_t *prev = NULL;
    Button_t *node = s_button_head;

    if (btn == NULL)
    {
        return BUTTON_ERROR;
    }

    while (node != NULL)
    {
        if (node == btn)
        {
            if (prev == NULL)
            {
                s_button_head = node->next;
            }
            else
            {
                prev->next = node->next;
            }
            btn->next = NULL;
            s_button_count--;
            return BUTTON_OK;
        }
        prev = node;
        node = node->next;
    }

    return BUTTON_ERROR; /* 未找到 */
}

/**
 * @brief   按键周期扫描处理
 * @note    调用周期应与 BUTTON_SCAN_PERIOD_MS 一致
 * @note    需要周期性调用，如在定时器中断中
 */
void Button_Tick(void)
{
    Button_t *node = s_button_head;

    /* 处理单按键 */
    while (node != NULL)
    {
        Button_StateMachine(node);
        node = node->next;
    }

#if BUTTON_COMBO_ENABLE
    /* 处理组合按键 */
    Button_ComboProcess();
#endif
}

/**
 * @brief   获取按键当前状态
 *
 * @param[in] btn  :按键指针
 *
 * @return uint8_t  :1表示按下，0表示未按下
 */
uint8_t Button_IsPressed(Button_t *btn)
{
    if (btn == NULL)
    {
        return 0;
    }
    return btn->is_pressed;
}

/**
 * @brief   获取按键连击次数
 *
 * @param[in] btn  :按键指针
 *
 * @return uint8_t  :连击次数
 */
uint8_t Button_GetClickCount(Button_t *btn)
{
    if (btn == NULL)
    {
        return 0;
    }
    return btn->click_cnt;
}

/**
 * @brief   获取按键上次事件
 *
 * @param[in] btn  :按键指针
 *
 * @return Button_Event_t  :上次事件
 */
Button_Event_t Button_GetLastEvent(Button_t *btn)
{
    if (btn == NULL)
    {
        return BUTTON_EVENT_NONE;
    }
    return btn->last_event;
}

/**
 * @brief   获取事件名称字符串
 *
 * @param[in] event  :事件枚举值
 *
 * @return const char*  :事件名称字符串,未找到返回"UNKNOWN"
 */
const char *Button_GetEventName(Button_Event_t event)
{
    if (event < 0 || event >= BUTTON_EVENT_MAX)
    {
        return "UNKNOWN";
    }
    if (event < sizeof(s_event_names) / sizeof(s_event_names[0]))
    {
        return s_event_names[event];
    }
    return "UNKNOWN";
}

/**
 * @brief 获取缓冲区数量
 *
 *
 * @return uint8_t  :已注册的按键数量
 */
uint8_t Button_GetCount(void)
{
    return s_button_count;
}

#if BUTTON_EVENT_BUFFER_ENABLE

/*============================================================================
 *                          事件缓冲区函数实现
 *============================================================================*/

/**
 * @brief   初始化事件缓冲区
 *
 *
 */
void Button_EventBuffer_Init(void)
{
    s_event_buffer.head         = 0;
    s_event_buffer.tail         = 0;
    s_event_buffer.count        = 0;
    s_event_buffer.overflow_cnt = 0;
    s_timestamp_ms              = 0;
}

/**
 * @brief   从缓冲区获取一个事件(取出后删除)
 *
 * @param[in] record  :事件记录指针(输出)
 *
 * @return Button_Status_t :状态码
 */
Button_Status_t Button_EventBuffer_Get(Button_EventRecord_t *record)
{
    if (record == NULL || s_event_buffer.count == 0)
    {
        return BUTTON_ERROR;
    }

    /* 读取事件 */
    *record = s_event_buffer.buffer[s_event_buffer.head];

    /* 更新头指针 */
    s_event_buffer.head = (s_event_buffer.head + 1) % BUTTON_EVENT_BUFFER_SIZE;
    s_event_buffer.count--;

    return BUTTON_OK;
}

/**
 * @brief   查看缓冲区中的事件(不删除)
 *
 * @param[in] record  :事件记录指针(输出)
 *
 * @return Button_Status_t :状态码
 */
Button_Status_t Button_EventBuffer_Peek(Button_EventRecord_t *record)
{
    if (record == NULL || s_event_buffer.count == 0)
    {
        return BUTTON_ERROR;
    }

    /* 只读取不删除 */
    *record = s_event_buffer.buffer[s_event_buffer.head];

    return BUTTON_OK;
}

/**
 * @brief   获取缓冲区中的事件数量
 *
 *
 * @return uint8_t  :事件数量
 */
uint8_t Button_EventBuffer_GetCount(void)
{
    return s_event_buffer.count;
}

/**
 * @brief   检查缓冲区是否为空
 *
 *
 * @return uint8_t  :1表示为空，0表示不为空
 */
Button_Status_t Button_EventBuffer_IsEmpty(void)
{
    return (s_event_buffer.count == 0) ? 1 : 0;
}

/**
 * @brief  检查缓冲区是否已满
 *
 *
 * @return uint8_t  :1表示已满，0表示未满
 */
Button_Status_t Button_EventBuffer_IsFull(void)
{
    return (s_event_buffer.count >= BUTTON_EVENT_BUFFER_SIZE) ? 1 : 0;
}

/**
 * @brief   清空事件缓冲区
 *
 *
 */
void Button_EventBuffer_Clear(void)
{
    s_event_buffer.head  = 0;
    s_event_buffer.tail  = 0;
    s_event_buffer.count = 0;
}

/**
 * @brief   获取缓冲区溢出次数
 *
 *
 * @return uint8_t  :溢出次数
 */
uint8_t Button_EventBuffer_GetOverflowCount(void)
{
    return s_event_buffer.overflow_cnt;
}

/**
 * @brief  设置当前时间戳
 *
 * @param[in] ms  :当前时间戳(ms)
 *
 */
void Button_SetTimestamp(uint32_t ms)
{
    s_timestamp_ms = ms;
}

/**
 * @brief  获取当前时间戳
 *
 *
 * @return uint32_t  :当前时间戳(ms)
 */
uint32_t Button_GetTimestamp(void)
{
    return s_timestamp_ms;
}

#endif /* BUTTON_EVENT_BUFFER_ENABLE */

#if BUTTON_COMBO_ENABLE

/*============================================================================
 *                          组合按键函数实现
 *============================================================================*/

/**
 * @brief   初始化组合按键
 *
 * @param[in] combo  :组合按键指针
 * @param[in] config  :组合按键配置指针
 *
 * @return Button_Status_t :状态码
 */
Button_Status_t Button_ComboInit(Button_Combo_t *combo, const Button_ComboConfig_t *config)
{
    if (combo == NULL || config == NULL)
    {
        return BUTTON_ERROR;
    }

    if (config->button_count == 0 || config->button_count > BUTTON_COMBO_MAX_KEYS)
    {
        return BUTTON_ERROR;
    }

    /* 复制配置 */
    combo->config = *config;

    /* 初始化状态 */
    combo->pressed_mask   = 0;
    combo->target_mask    = 0;
    combo->timeout_cnt    = 0;
    combo->hold_cnt       = 0;
    combo->state          = BUTTON_COMBO_STATE_IDLE;
    combo->hold_triggered = 0;
    combo->next           = NULL;

    /* 计算目标掩码 */
    for (uint8_t i = 0; i < config->button_count; i++)
    {
        combo->target_mask |= (1 << i);
    }

    return BUTTON_OK;
}

/**
 * @brief   启动组合按键(添加到检测链表)
 *
 * @param[in] combo  :组合按键指针
 *
 * @return Button_Status_t :状态码
 */
Button_Status_t Button_ComboStart(Button_Combo_t *combo)
{
    Button_Combo_t *node;

    if (combo == NULL)
    {
        return BUTTON_ERROR;
    }

    /* 检查是否已经在链表中 */
    node = s_combo_head;
    while (node != NULL)
    {
        if (node == combo)
        {
            return BUTTON_OK; /* 已存在 */
        }
        node = node->next;
    }

    /* 添加到链表头部 */
    combo->next  = s_combo_head;
    s_combo_head = combo;
    s_combo_count++;

    return BUTTON_OK;
}

/**
 * @brief   停止组合按键(从检测链表移除)
 *
 * @param[in] combo  :组合按键指针
 *
 * @return Button_Status_t :状态码
 */
Button_Status_t Button_ComboStop(Button_Combo_t *combo)
{
    Button_Combo_t *prev = NULL;
    Button_Combo_t *node = s_combo_head;

    if (combo == NULL)
    {
        return BUTTON_ERROR;
    }

    while (node != NULL)
    {
        if (node == combo)
        {
            if (prev == NULL)
            {
                s_combo_head = node->next;
            }
            else
            {
                prev->next = node->next;
            }
            combo->next = NULL;
            s_combo_count--;
            return BUTTON_OK;
        }
        prev = node;
        node = node->next;
    }

    return BUTTON_ERROR; /* 未找到 */
}

/**
 * @brief   注册组合按键事件回调函数
 *
 * @param[in] combo  :组合按键指针
 * @param[in] callback  :回调函数指针
 *
 * @return Button_Status_t :状态码
 */
Button_Status_t Button_ComboRegisterCallback(Button_Combo_t *combo, Button_ComboEventCallback_t callback)
{
    if (combo == NULL)
    {
        return BUTTON_ERROR;
    }

    combo->config.callback = callback;
    return BUTTON_OK;
}

/**
 * @brief   获取已注册的组合按键数量
 *
 * @return uint8_t  :组合按键数量
 */
uint8_t Button_ComboGetCount(void)
{
    return s_combo_count;
}

/*============================================================================
 *                          组合按键私有函数实现
 *============================================================================*/

/**
 * @brief   组合按键处理
 */
static void Button_ComboProcess(void)
{
    Button_Combo_t *combo = s_combo_head;

    while (combo != NULL)
    {
        Button_ComboCheck(combo);
        combo = combo->next;
    }
}

/**
 * @brief   检查单个组合按键状态
 *
 * @param[in] combo  :组合按键指针
 */
static void Button_ComboCheck(Button_Combo_t *combo)
{
    uint8_t current_mask = Button_ComboGetPressedMask(combo);

    switch (combo->state)
    {
        case BUTTON_COMBO_STATE_IDLE:
            if (current_mask != 0)
            {
                combo->pressed_mask   = current_mask;
                combo->timeout_cnt    = 0;
                combo->hold_cnt       = 0;
                combo->hold_triggered = 0;
                combo->state          = BUTTON_COMBO_STATE_DETECTING;
            }
            break;

        case BUTTON_COMBO_STATE_DETECTING:
            combo->pressed_mask |= current_mask;
            combo->timeout_cnt++;

            if (combo->pressed_mask == combo->target_mask)
            {
                /* 组合按键成功检测 */
                combo->state    = BUTTON_COMBO_STATE_ACTIVE;
                combo->hold_cnt = 0;
                if (combo->config.callback)
                {
                    combo->config.callback(combo, BUTTON_COMBO_EVENT_PRESS);
                }
            }
            else if (combo->timeout_cnt >= GET_COMBO_TIMEOUT_TICKS(combo))
            {
                /* 超时，重置状态 */
                combo->state        = BUTTON_COMBO_STATE_IDLE;
                combo->pressed_mask = 0;
            }
            break;

        case BUTTON_COMBO_STATE_ACTIVE:
            if (current_mask == combo->target_mask)
            {
                /* 组合按键保持按下 */
                combo->hold_cnt++;

                /* 检测长按 */
                if (!combo->hold_triggered && combo->config.hold_ms > 0 &&
                    combo->hold_cnt >= GET_COMBO_HOLD_TICKS(combo))
                {
                    combo->hold_triggered = 1;
                    if (combo->config.callback)
                    {
                        combo->config.callback(combo, BUTTON_COMBO_EVENT_HOLD);
                    }
                }
            }
            else
            {
                /* 有按键释放，组合按键结束 */
                combo->state        = BUTTON_COMBO_STATE_IDLE;
                combo->pressed_mask = 0;
                if (combo->config.callback)
                {
                    combo->config.callback(combo, BUTTON_COMBO_EVENT_RELEASE);
                }
            }
            break;
    }
}

/**
 * @brief   获取组合按键中当前按下的按键掩码
 *
 * @param[in] combo  :组合按键指针
 *
 * @return uint8_t  :按下的按键掩码
 */
static uint8_t Button_ComboGetPressedMask(Button_Combo_t *combo)
{
    uint8_t mask = 0;

    for (uint8_t i = 0; i < combo->config.button_count; i++)
    {
        Button_t *btn = Button_FindByID(combo->config.button_ids[i]);
        if (btn != NULL && Button_IsPressed(btn))
        {
            mask |= (1 << i);
        }
    }

    return mask;
}

/**
 * @brief   通知组合按键系统按键事件
 *
 * @param[in] button_id  :按键ID
 * @param[in] event  :按键事件
 */
static void Button_ComboNotify(uint8_t button_id, Button_Event_t event)
{
    /* 这个函数由Button_TriggerEvent调用，用于通知组合按键系统 */
    /* 具体的处理在Button_ComboProcess中进行 */
    (void) button_id;
    (void) event;
}

/**
 * @brief   在组合按键中查找指定按键的索引
 *
 * @param[in] combo  :组合按键指针
 * @param[in] button_id  :按键ID
 *
 * @return uint8_t  :索引值，未找到返回0xFF
 */
static uint8_t Button_ComboFindButtonIndex(Button_Combo_t *combo, uint8_t button_id)
{
    for (uint8_t i = 0; i < combo->config.button_count; i++)
    {
        if (combo->config.button_ids[i] == button_id)
        {
            return i;
        }
    }
    return 0xFF;
}

#endif /* BUTTON_COMBO_ENABLE */