# 组合按键使用指南

## 快速开始

### 1. 启用组合按键功能
在 `Button.h` 中确保以下配置：
```c
#define BUTTON_COMBO_ENABLE         1    /* 启用组合按键功能 */
#define BUTTON_COMBO_MAX_KEYS       4    /* 最大组合按键数量 */
#define BUTTON_COMBO_TIMEOUT_MS     1000 /* 检测超时时间 */
```

### 2. 定义按键ID
```c
#define KEY_CTRL    1
#define KEY_ALT     2  
#define KEY_DEL     3
```

### 3. 创建组合按键实例
```c
static Button_Combo_t combo_reset;
```

### 4. 配置组合按键
```c
Button_ComboConfig_t config = {
    .combo_id = 1,
    .button_ids = {KEY_CTRL, KEY_ALT, KEY_DEL},  // 按键ID数组
    .button_count = 3,                           // 参与组合的按键数量
    .timeout_ms = 1000,                          // 检测超时时间
    .hold_ms = 2000,                             // 长按触发时间
    .callback = combo_callback                   // 事件回调函数
};
```

### 5. 实现回调函数
```c
void combo_callback(Button_Combo_t *combo, Button_ComboEvent_t event)
{
    switch (event)
    {
        case BUTTON_COMBO_EVENT_PRESS:
            printf("组合按键按下\n");
            break;
            
        case BUTTON_COMBO_EVENT_RELEASE:
            printf("组合按键释放\n");
            break;
            
        case BUTTON_COMBO_EVENT_HOLD:
            printf("组合按键长按\n");
            break;
    }
}
```

### 6. 初始化和启动
```c
Button_ComboInit(&combo_reset, &config);
Button_ComboStart(&combo_reset);
```

## 在main函数中使用Button_Tick()

### 方法一：裸机主循环调用
```c
#include "button.h"

int main(void)
{
    /* 系统初始化 */
    SystemClock_Config();
    GPIO_Init();
    
    /* 按键系统初始化 */
    InitButtons();      // 初始化所有单按键
    InitComboKeys();    // 初始化组合按键
    
    /* 主循环 */
    uint32_t last_tick = HAL_GetTick();
    while (1)
    {
        uint32_t current_tick = HAL_GetTick();
        
        /* 每10ms执行一次按键扫描 */
        if (current_tick - last_tick >= BUTTON_SCAN_PERIOD_MS)
        {
            Button_Tick();  // 执行按键扫描
            last_tick = current_tick;
        }
        
        /* 其他业务逻辑 */
        ProcessOtherTasks();
    }
}
```

### 方法二：使用延时函数
```c
int main(void)
{
    /* 系统和按键初始化 */
    SystemInit();
    InitButtons();
    InitComboKeys();
    
    while (1)
    {
        Button_Tick();                    // 执行按键扫描
        HAL_Delay(BUTTON_SCAN_PERIOD_MS); // 延时10ms
        
        /* 在这里添加其他需要周期执行的任务 */
        UpdateDisplay();
        ProcessCommunication();
    }
}
```

### 方法三：定时器中断调用（推荐）
```c
/* 定时器中断服务函数 */
void TIM2_IRQHandler(void)
{
    if (__HAL_TIM_GET_FLAG(&htim2, TIM_FLAG_UPDATE) != RESET)
    {
        __HAL_TIM_CLEAR_IT(&htim2, TIM_IT_UPDATE);
        
        Button_Tick();  // 在中断中调用，确保精确的10ms周期
    }
}

int main(void)
{
    /* 初始化 */
    SystemInit();
    InitButtons();
    InitComboKeys();
    
    /* 启动10ms定时器 */
    HAL_TIM_Base_Start_IT(&htim2);
    
    /* 主循环处理其他任务 */
    while (1)
    {
        ProcessMainTasks();
        HAL_Delay(1);  // 短延时，避免CPU占用过高
    }
}
```

### 方法四：RTOS任务中调用
```c
/* 按键扫描任务 */
void ButtonScanTask(void *argument)
{
    InitButtons();
    InitComboKeys();
    
    for(;;)
    {
        Button_Tick();                              // 执行按键扫描
        osDelay(pdMS_TO_TICKS(BUTTON_SCAN_PERIOD_MS)); // RTOS延时
    }
}

int main(void)
{
    /* 系统初始化 */
    SystemInit();
    
    /* 创建按键扫描任务 */
    osThreadNew(ButtonScanTask, NULL, &buttonTask_attributes);
    
    /* 启动调度器 */
    osKernelStart();
    
    /* 不会执行到这里 */
    while (1) {}
}
```

### 注意事项

1. **扫描周期**: 必须严格按照 `BUTTON_SCAN_PERIOD_MS`（默认10ms）的周期调用
2. **时间精度**: 定时器中断方式精度最高，主循环方式可能受其他任务影响
3. **CPU占用**: 避免在主循环中无延时连续调用，会导致CPU占用过高
4. **中断安全**: 如果在中断中调用，确保中断优先级设置合理

## 工作原理

### 状态机转换
```
IDLE → DETECTING → ACTIVE
  ↑        ↓         ↓
  └────────┴─────────┘
```

### 检测逻辑
1. **IDLE状态**: 等待任意组合按键按下
2. **DETECTING状态**: 
   - 在超时时间内收集按键按下
   - 如果收集到所有目标按键 → 进入ACTIVE状态
   - 如果超时 → 返回IDLE状态
3. **ACTIVE状态**:
   - 触发PRESS事件
   - 检测长按(可选)
   - 等待按键释放 → 触发RELEASE事件 → 返回IDLE状态

## API参考

### 初始化函数
```c
Button_Status_t Button_ComboInit(Button_Combo_t *combo, const Button_ComboConfig_t *config);
```

### 控制函数
```c
Button_Status_t Button_ComboStart(Button_Combo_t *combo);
Button_Status_t Button_ComboStop(Button_Combo_t *combo);
Button_Status_t Button_ComboRegisterCallback(Button_Combo_t *combo, Button_ComboEventCallback_t callback);
```

### 查询函数
```c
uint8_t Button_ComboGetCount(void);
```

## 注意事项

1. **按键顺序**: 组合按键的按下顺序不重要，只要在超时时间内同时按下即可
2. **超时设置**: 合理设置timeout_ms，太短可能导致误判，太长影响用户体验
3. **内存开销**: 每个组合按键实例约占用24字节内存
4. **性能影响**: 组合按键检测会增加少量CPU开销，在Button_Tick()中处理

## 常见问题

**Q: 为什么组合按键没有响应？**
A: 检查以下几点：
- 确保所有参与组合的单按键都已正确初始化并启动
- 检查按键ID是否正确
- 确认超时时间设置是否合理
- 验证回调函数是否正确注册

**Q: 如何禁用组合按键功能？**
A: 设置 `BUTTON_COMBO_ENABLE = 0`，重新编译即可

**Q: 可以设置同一个按键参与多个组合吗？**
A: 可以，但需要注意优先级和冲突处理

**Q: 长按功能是可选的吗？**
A: 是的，设置 `hold_ms = 0` 即可禁用长按检测

**Q: 在main函数中调用Button_Tick()会影响系统性能吗？**
A: 正常情况下影响很小，但需要注意：
- 确保按10ms周期调用，不要过于频繁
- 推荐使用定时器中断方式，避免主循环阻塞
- 如果系统负载较高，考虑降低扫描频率

**Q: Button_Tick()可以在中断中调用吗？**
A: 可以，但注意：
- 确保中断优先级合理
- 回调函数中不要执行耗时操作
- 避免在回调中调用可能阻塞的函数

**Q: 如何测试按键扫描周期是否准确？**
A: 可以在Button_Tick()中添加计数器或时间戳，通过示波器或调试器观察调用间隔