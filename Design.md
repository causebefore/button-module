# Button Module的设计说明

本文档详细介绍了Button模块的设计理念、架构和实现细节，旨在帮助开发者理解模块的工作原理及其使用方法。

## 设计目标

Button模块旨在提供一个高效、可靠且易于使用的按键处理框架，满足嵌入式系统中多样化的按键事件需求。其设计目标包括：

- **高性能**：采用轻量级状态机设计，确保在资源受限的环境中高效运行。
- **多事件支持**：支持单击、双击、长按、连击等多种按键事件。
- **高度可配置**：允许用户自定义时间参数和事件过滤，满足不同应用需求。
- **易于集成**：提供简洁的API，方便与其他模块协同工作。
- **可移植性强**：设计为平台无关，易于在不同硬件和操作系统上移植。
- **调试支持**：内置调试功能，便于开发和问题排查。

## 架构设计

Button模块采用模块化设计，主要包括以下几个核心组件：

1. **按键结构体（Button_t）**：封装按键的状态、配置和回调函数，所有按键实例均基于该结构体。
2. **状态机**：实现按键状态的转换逻辑，处理按键事件的检测和响应。
3. **事件缓冲区**：用于存储检测到的按键事件，支持异步处理。
4. **配置管理**：提供接口设置按键的时间参数和事件过滤选项。
5. **回调机制**：允许用户注册自定义的事件处理函数，实现按键事件的响应。

## 实现细节

**按键结构体（Button_t）**：

```c
    typedef struct Button
    {
        /* 用户配置 */
        uint8_t                id;           /* 按键唯一ID */
        const char            *name;         /* 按键名称 */
        Button_ReadPin_t       read_pin;     /* 读取引脚函数 */
        void                  *user_data;    /* 用户数据指针 */
        Button_EventCallback_t callback;     /* 事件回调函数 */
        uint8_t                active_level; /* 按下时的有效电平 */
        uint16_t               event_mask;   /* 事件过滤掩码 */
        Button_Config_t        config;       /* 时间配置 */

        /* 内部状态 */
        Button_State_t state;           /* 状态机状态 */
        uint8_t        current_level;   /* 当前电平 */
        uint8_t        last_level;      /* 上次电平 */
        uint16_t       debounce_cnt;    /* 消抖计数器 */
        uint16_t       press_cnt;       /* 按下计数器 */
        uint16_t       long_press_cnt;  /* 长按计数器 */
        uint16_t       wait_double_cnt; /* 等待双击计数器 */
        uint8_t        click_cnt;       /* 连击计数 */
        uint8_t        is_pressed;      /* 按键是否处于按下状态 */
        uint8_t        long_press_flag; /* 长按标志 */
        uint8_t        startup_skip;    /* 启动稳定期跳过标志 */
        Button_Event_t last_event;      /* 上次事件 */

        /* 链表节点 */
        struct Button *next; /* 下一个按键节点 */
    } Button_t;
```

-- 按键相关属性说明 --
id: 按键的唯一标识符，用于区分不同的按键实例。
name: 按键的名称，便于调试和日志记录。
read_pin: **Button_ReadPin_t**类型函数指针，用于读取按键连接的GPIO引脚电平状态。
user_data: 用户自定义数据指针，可用于存储与按键相关的上下文信息。
callback: **Button_EventCallback_t**类型事件回调函数指针，当按键事件发生时调用该函数，实现用户自定义的事件处理逻辑。
active_level: 定义按键按下时的有效电平（0或1），用于判断按键状态。
event_mask: 事件过滤掩码，允许用户指定感兴趣的按键事件类型，定义在**Button_Event_t**枚举中。
config: **Button_Config_t**结构体，包含按键的时间参数配置，如消抖时间、长按时间等。

-- 内部状态说明 --
state: 当前按键的状态机状态，定义在**Button_State_t**枚举中。
current_level: 当前读取的按键电平状态，用于检测按键按下和释放，用active_level进行比较。
last_level: 上一次读取的按键电平状态，用于检测电平变化。
debounce_cnt: 消抖计数器，用于实现按键消抖逻辑。
press_cnt: 按下计数器，用于记录按键持续按下的时间。
long_press_cnt: 长按计数器，用于检测长按事件。
wait_double_cnt: 等待双击计数器，用于检测双击事件的时间间隔。
click_cnt: 连击计数器，用于记录连续点击的次数。
is_pressed: 按键是否处于按下状态。
long_press_flag: 长按标志。
startup_skip: 启动稳定期跳过标志。
last_event: 上次事件。

-- 链表节点 --
next: 指向下一个按键节点的指针，实现按键实例的链表管理。

## 状态机实现

Button模块采用状态机设计，定义了多个状态以处理按键的不同事件。主要状态包括：

``` c
    typedef enum
    {
        BUTTON_STATE_IDLE = 0,    /* 空闲状态 */
        BUTTON_STATE_DEBOUNCE,    /* 消抖状态 */
        BUTTON_STATE_PRESSED,     /* 按下状态 */
        BUTTON_STATE_WAIT_DOUBLE, /* 等待双击状态 */
        BUTTON_STATE_LONG_PRESS,  /* 长按状态 */
    } Button_State_t;
```

每个状态对应特定的按键事件处理逻辑，通过状态转换实现对按键事件的检测和响应。

## 状态转换图

```mermaid
stateDiagram-v2
    [*] --> IDLE : 初始化
    
    IDLE --> DEBOUNCE : 检测到按键按下
    DEBOUNCE --> PRESSED : 消抖时间到<br/>确认按下<br/>[触发PRESS事件]
    DEBOUNCE --> IDLE : 消抖时间到<br/>未按下(抖动)
    
    PRESSED --> LONG_PRESS : 按住时间达到长按阈值<br/>[触发LONG_PRESS_START事件]
    PRESSED --> WAIT_DOUBLE : 按键释放<br/>[触发RELEASE事件]
    
    WAIT_DOUBLE --> DEBOUNCE : 再次按下
    WAIT_DOUBLE --> IDLE : 超时判定为单击<br/>[触发CLICK事件]
    WAIT_DOUBLE --> IDLE : 超时判定为双击<br/>[触发DOUBLE_CLICK事件]
    WAIT_DOUBLE --> IDLE : 超时判定为多击<br/>[触发MULTI_CLICK事件]
    
    LONG_PRESS --> LONG_PRESS : 继续按下<br/>达到持续触发时间<br/>[触发LONG_PRESS_HOLD事件]
    LONG_PRESS --> IDLE : 按键释放<br/>[触发LONG_PRESS_END事件]
    
    note right of IDLE
        空闲状态<br/>
        等待按键按下
    end note
    
    note right of DEBOUNCE
        消抖状态<br/>
        确认按键是否真正按下
    end note
    
    note right of PRESSED
        按下状态<br/>
        检测长按或释放
    end note
    
    note right of WAIT_DOUBLE
        等待双击状态<br/>
        判断点击类型
    end note
    
    note right of LONG_PRESS
        长按状态<br/>
        持续触发长按事件
    end note
```

该状态转换图展示了Button模块的状态机设计，描述了各状态之间的转换条件及对应的按键事件触发情况。

## 缓冲区实现

Button模块使用环形缓冲区存储检测到的按键事件，支持异步处理。缓冲区结构体定义如下：

```c
    typedef struct
    {
        Button_Event_t events[BUTTON_EVENT_BUFFER_SIZE]; /* 事件数组 */
        uint8_t        head;                             /* 头指针 */
        uint8_t        tail;                             /* 尾指针 */
        uint8_t        count;                            /* 当前事件数量 */
    } Button_EventBuffer_t;
```

- events: 存储按键事件的数组，大小由BUTTON_EVENT_BUFFER_SIZE宏定义  
- head: 指向缓冲区头部的索引，用于读取事件。  
- tail: 指向缓冲区尾部的索引，用于写入事件。  
- count: 当前缓冲区中存储的事件数量。
缓冲区采用环形结构，当写入事件时，如果达到数组末尾，则回绕到数组开头，实现高效的事件存储和读取。
