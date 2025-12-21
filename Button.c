/**
 * @file    button.c
 * @brief   按键驱动框架实现
 */

#include "button.h"

/*============================================================================
 *                              私有变量
 *============================================================================*/

/* 按键链表头指针 */
static Button_t *s_button_head = NULL;

/* 已注册的按键数量 */
static uint8_t s_button_count = 0;

#if BUTTON_EVENT_BUFFER_ENABLE
/* 事件缓冲区 */
static Button_EventBuffer_t s_event_buffer;

/* 系统时间戳 */
static uint32_t s_timestamp_ms = 0;
#endif

/*============================================================================
 *                              私有宏定义
 *============================================================================*/

/* 时间转换为扫描次数 */
#define MS_TO_TICKS(ms)             ((ms) / BUTTON_SCAN_PERIOD_MS)

/* 获取按键的消抖扫描次数 */
#define GET_DEBOUNCE_TICKS(btn)         MS_TO_TICKS((btn)->config.debounce_ms)

/* 获取按键的长按扫描次数 */
#define GET_LONG_PRESS_TICKS(btn)       MS_TO_TICKS((btn)->config.long_press_ms)

/* 获取按键的长按持续扫描次数 */
#define GET_LONG_PRESS_HOLD_TICKS(btn)  MS_TO_TICKS((btn)->config.long_press_hold_ms)

/* 获取按键的双击间隔扫描次数 */
#define GET_DOUBLE_CLICK_TICKS(btn)     MS_TO_TICKS((btn)->config.double_click_ms)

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

#if BUTTON_EVENT_BUFFER_ENABLE
/**
 * @brief   向缓冲区添加事件
 */
static void Button_EventBuffer_Put(Button_t *btn, Button_Event_t event)
{
    if (s_event_buffer.count >= BUTTON_EVENT_BUFFER_SIZE) {
        /* 缓冲区已满，溢出计数+1 */
        s_event_buffer.overflow_cnt++;
        return;
    }
    
    /* 写入事件 */
    s_event_buffer.buffer[s_event_buffer.tail].button = btn;
    s_event_buffer.buffer[s_event_buffer.tail].event = event;
    s_event_buffer.buffer[s_event_buffer.tail].click_cnt = btn->click_cnt;
    s_event_buffer.buffer[s_event_buffer.tail].timestamp = s_timestamp_ms;
    
    /* 更新尾指针 */
    s_event_buffer.tail = (s_event_buffer.tail + 1) % BUTTON_EVENT_BUFFER_SIZE;
    s_event_buffer.count++;
}
#endif

/**
 * @brief   触发按键事件
 */
static void Button_TriggerEvent(Button_t *btn, Button_Event_t event)
{
    btn->last_event = event;
    
    /* 检查事件过滤器 */
    if ((btn->event_mask & (1 << event)) == 0) {
        return;  /* 事件被过滤 */
    }
    
#if BUTTON_EVENT_BUFFER_ENABLE
    /* 将事件加入缓冲区 */
    Button_EventBuffer_Put(btn, event);
#endif
    
    if (btn->callback != NULL) {
        btn->callback(btn, event);
    }
}

/**
 * @brief   读取按键电平
 */
static uint8_t Button_ReadLevel(Button_t *btn)
{
    if (btn->read_pin != NULL) {
        return btn->read_pin(btn->user_data);
    }
    return !btn->active_level;  /* 默认返回非按下状态 */
}

/**
 * @brief   判断按键是否按下
 */
static uint8_t Button_IsActive(Button_t *btn)
{
    return (btn->current_level == btn->active_level) ? 1 : 0;
}

/**
 * @brief   按键状态机处理
 */
static void Button_StateMachine(Button_t *btn)
{
    /* 读取当前电平 */
    btn->current_level = Button_ReadLevel(btn);
    
    /* 启动稳定期：等待按键释放后才开始正常检测 */
    if (btn->startup_skip) {
        if (!Button_IsActive(btn)) {
            btn->startup_skip = 0;  /* 按键已释放，清除跳过标志 */
        }
        btn->last_level = btn->current_level;
        return;  /* 跳过本次处理 */
    }
    
    switch (btn->state) {
        case BUTTON_STATE_IDLE:
            /* 空闲状态：检测按键按下 */
            if (Button_IsActive(btn)) {
                btn->state = BUTTON_STATE_DEBOUNCE;
                btn->debounce_cnt = 0;
            }
            break;
            
        case BUTTON_STATE_DEBOUNCE:
            /* 消抖状态 */
            btn->debounce_cnt++;
            if (btn->debounce_cnt >= GET_DEBOUNCE_TICKS(btn)) {
                if (Button_IsActive(btn)) {
                    /* 确认按下 */
                    btn->is_pressed = 1;
                    btn->press_cnt = 0;
                    btn->long_press_flag = 0;
                    btn->state = BUTTON_STATE_PRESSED;
                    Button_TriggerEvent(btn, BUTTON_EVENT_PRESS);
                } else {
                    /* 抖动，返回空闲 */
                    btn->state = BUTTON_STATE_IDLE;
                }
            }
            break;
            
        case BUTTON_STATE_PRESSED:
            /* 按下状态：检测长按或释放 */
            if (Button_IsActive(btn)) {
                btn->press_cnt++;
                
                /* 检测长按 */
                if (btn->press_cnt >= GET_LONG_PRESS_TICKS(btn)) {
                    if (!btn->long_press_flag) {
                        btn->long_press_flag = 1;
                        btn->long_press_cnt = 0;
                        btn->click_cnt = 0;  /* 长按清除连击计数 */
                        btn->state = BUTTON_STATE_LONG_PRESS;
                        Button_TriggerEvent(btn, BUTTON_EVENT_LONG_PRESS_START);
                    }
                }
            } else {
                /* 按键释放 */
                btn->is_pressed = 0;
                btn->debounce_cnt = 0;
                
                /* 短按释放，进入等待双击状态 */
                btn->click_cnt++;
                btn->wait_double_cnt = 0;
                btn->state = BUTTON_STATE_WAIT_DOUBLE;
                Button_TriggerEvent(btn, BUTTON_EVENT_RELEASE);
            }
            break;
            
        case BUTTON_STATE_WAIT_DOUBLE:
            /* 等待双击状态 */
            btn->wait_double_cnt++;
            
            if (Button_IsActive(btn)) {
                /* 再次按下，进入消抖 */
                btn->state = BUTTON_STATE_DEBOUNCE;
                btn->debounce_cnt = 0;
            } else if (btn->wait_double_cnt >= GET_DOUBLE_CLICK_TICKS(btn)) {
                /* 超时，确定点击类型 */
                if (btn->click_cnt == 1) {
                    Button_TriggerEvent(btn, BUTTON_EVENT_CLICK);
                } else if (btn->click_cnt == 2) {
                    Button_TriggerEvent(btn, BUTTON_EVENT_DOUBLE_CLICK);
                } else if (btn->click_cnt > 2) {
                    Button_TriggerEvent(btn, BUTTON_EVENT_MULTI_CLICK);
                }
                btn->click_cnt = 0;
                btn->state = BUTTON_STATE_IDLE;
            }
            break;
            
        case BUTTON_STATE_LONG_PRESS:
            /* 长按状态 */
            if (Button_IsActive(btn)) {
                btn->long_press_cnt++;
                
                /* 长按持续触发 */
                if (btn->long_press_cnt >= GET_LONG_PRESS_HOLD_TICKS(btn)) {
                    btn->long_press_cnt = 0;
                    Button_TriggerEvent(btn, BUTTON_EVENT_LONG_PRESS_HOLD);
                }
            } else {
                /* 长按释放 */
                btn->is_pressed = 0;
                btn->state = BUTTON_STATE_IDLE;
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
 * @brief   获取默认时间配置
 */
void Button_GetDefaultConfig(Button_Config_t *config)
{
    if (config != NULL) {
        config->debounce_ms = BUTTON_DEBOUNCE_TIME_MS;
        config->long_press_ms = BUTTON_LONG_PRESS_TIME_MS;
        config->long_press_hold_ms = BUTTON_LONG_PRESS_HOLD_MS;
        config->double_click_ms = BUTTON_DOUBLE_CLICK_TIME_MS;
    }
}

/**
 * @brief   初始化按键(使用自定义时间配置)
 */
int Button_InitEx(Button_t *btn, uint8_t id, const char *name, Button_ReadPin_t read_pin, 
                  void *user_data, uint8_t active_level, const Button_Config_t *config)
{
    if (btn == NULL || read_pin == NULL) {
        return -1;
    }
    
    /* 初始化配置 */
    btn->id = id;
    btn->name = name;
    btn->read_pin = read_pin;
    btn->user_data = user_data;
    btn->active_level = active_level;
    btn->callback = NULL;
    btn->event_mask = BUTTON_EVENT_MASK_ALL;  /* 默认响应所有事件 */
    
    /* 初始化时间配置 */
    if (config != NULL) {
        btn->config = *config;
    } else {
        Button_GetDefaultConfig(&btn->config);
    }
    
    /* 初始化状态 */
    btn->state = BUTTON_STATE_IDLE;
    /* 读取实际引脚电平作为初始状态，避免上电误触发 */
    btn->current_level = btn->read_pin(btn->user_data);
    btn->last_level = btn->current_level;
    btn->debounce_cnt = 0;
    btn->press_cnt = 0;
    btn->long_press_cnt = 0;
    btn->wait_double_cnt = 0;
    btn->click_cnt = 0;
    btn->is_pressed = 0;
    btn->long_press_flag = 0;
    /* 如果初始化时检测到是按下状态，设置启动跳过标志 */
    btn->startup_skip = (btn->current_level == btn->active_level) ? 1 : 0;
    btn->last_event = BUTTON_EVENT_NONE;
    btn->next = NULL;
    
    return 0;
}

/**
 * @brief   初始化按键(使用默认时间配置)
 */
int Button_Init(Button_t *btn, uint8_t id, const char *name, Button_ReadPin_t read_pin, 
                void *user_data, uint8_t active_level)
{
    return Button_InitEx(btn, id, name, read_pin, user_data, active_level, NULL);
}

/**
 * @brief   设置事件过滤器
 */
int Button_SetEventFilter(Button_t *btn, uint16_t event_mask)
{
    if (btn == NULL) {
        return -1;
    }
    
    btn->event_mask = event_mask;
    return 0;
}

/**
 * @brief   获取按键ID
 */
uint8_t Button_GetID(Button_t *btn)
{
    if (btn == NULL) {
        return 0xFF;
    }
    return btn->id;
}

/**
 * @brief   通过ID查找按键
 */
Button_t* Button_FindByID(uint8_t id)
{
    Button_t *node = s_button_head;
    
    while (node != NULL) {
        if (node->id == id) {
            return node;
        }
        node = node->next;
    }
    
    return NULL;
}

/**
 * @brief   设置按键时间配置
 */
int Button_SetConfig(Button_t *btn, const Button_Config_t *config)
{
    if (btn == NULL || config == NULL) {
        return -1;
    }
    
    btn->config = *config;
    return 0;
}

/**
 * @brief   注册按键事件回调函数
 */
int Button_RegisterCallback(Button_t *btn, Button_EventCallback_t callback)
{
    if (btn == NULL) {
        return -1;
    }
    
    btn->callback = callback;
    return 0;
}

/**
 * @brief   启动按键(添加到扫描链表)
 */
int Button_Start(Button_t *btn)
{
    Button_t *node;
    
    if (btn == NULL) {
        return -1;
    }
    
    /* 检查是否已经在链表中 */
    node = s_button_head;
    while (node != NULL) {
        if (node == btn) {
            return 0;  /* 已存在 */
        }
        node = node->next;
    }
    
    /* 添加到链表头部 */
    btn->next = s_button_head;
    s_button_head = btn;
    s_button_count++;
    
    return 0;
}

/**
 * @brief   停止按键(从扫描链表移除)
 */
int Button_Stop(Button_t *btn)
{
    Button_t *prev = NULL;
    Button_t *node = s_button_head;
    
    if (btn == NULL) {
        return -1;
    }
    
    while (node != NULL) {
        if (node == btn) {
            if (prev == NULL) {
                s_button_head = node->next;
            } else {
                prev->next = node->next;
            }
            btn->next = NULL;
            s_button_count--;
            return 0;
        }
        prev = node;
        node = node->next;
    }
    
    return -1;  /* 未找到 */
}

/**
 * @brief   按键周期扫描处理
 */
void Button_Tick(void)
{
    Button_t *node = s_button_head;
    
    while (node != NULL) {
        Button_StateMachine(node);
        node = node->next;
    }
}

/**
 * @brief   获取按键当前状态
 */
uint8_t Button_IsPressed(Button_t *btn)
{
    if (btn == NULL) {
        return 0;
    }
    return btn->is_pressed;
}

/**
 * @brief   获取按键连击次数
 */
uint8_t Button_GetClickCount(Button_t *btn)
{
    if (btn == NULL) {
        return 0;
    }
    return btn->click_cnt;
}

/**
 * @brief   获取按键上次事件
 */
Button_Event_t Button_GetLastEvent(Button_t *btn)
{
    if (btn == NULL) {
        return BUTTON_EVENT_NONE;
    }
    return btn->last_event;
}

/**
 * @brief   获取事件名称字符串
 */
const char* Button_GetEventName(Button_Event_t event)
{
    if (event < sizeof(s_event_names) / sizeof(s_event_names[0])) {
        return s_event_names[event];
    }
    return "UNKNOWN";
}

/**
 * @brief   获取已注册的按键数量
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
 */
void Button_EventBuffer_Init(void)
{
    s_event_buffer.head = 0;
    s_event_buffer.tail = 0;
    s_event_buffer.count = 0;
    s_event_buffer.overflow_cnt = 0;
    s_timestamp_ms = 0;
}

/**
 * @brief   从缓冲区获取一个事件(取出后删除)
 */
int Button_EventBuffer_Get(Button_EventRecord_t *record)
{
    if (record == NULL || s_event_buffer.count == 0) {
        return -1;
    }
    
    /* 读取事件 */
    *record = s_event_buffer.buffer[s_event_buffer.head];
    
    /* 更新头指针 */
    s_event_buffer.head = (s_event_buffer.head + 1) % BUTTON_EVENT_BUFFER_SIZE;
    s_event_buffer.count--;
    
    return 0;
}

/**
 * @brief   查看缓冲区中的事件(不删除)
 */
int Button_EventBuffer_Peek(Button_EventRecord_t *record)
{
    if (record == NULL || s_event_buffer.count == 0) {
        return -1;
    }
    
    /* 只读取不删除 */
    *record = s_event_buffer.buffer[s_event_buffer.head];
    
    return 0;
}

/**
 * @brief   获取缓冲区中的事件数量
 */
uint8_t Button_EventBuffer_GetCount(void)
{
    return s_event_buffer.count;
}

/**
 * @brief   检查缓冲区是否为空
 */
uint8_t Button_EventBuffer_IsEmpty(void)
{
    return (s_event_buffer.count == 0) ? 1 : 0;
}

/**
 * @brief   检查缓冲区是否已满
 */
uint8_t Button_EventBuffer_IsFull(void)
{
    return (s_event_buffer.count >= BUTTON_EVENT_BUFFER_SIZE) ? 1 : 0;
}

/**
 * @brief   清空事件缓冲区
 */
void Button_EventBuffer_Clear(void)
{
    s_event_buffer.head = 0;
    s_event_buffer.tail = 0;
    s_event_buffer.count = 0;
}

/**
 * @brief   获取缓冲区溢出次数
 */
uint8_t Button_EventBuffer_GetOverflowCount(void)
{
    return s_event_buffer.overflow_cnt;
}

/**
 * @brief   设置系统时间戳
 */
void Button_SetTimestamp(uint32_t ms)
{
    s_timestamp_ms = ms;
}

/**
 * @brief   获取当前时间戳
 */
uint32_t Button_GetTimestamp(void)
{
    return s_timestamp_ms;
}

#endif /* BUTTON_EVENT_BUFFER_ENABLE */