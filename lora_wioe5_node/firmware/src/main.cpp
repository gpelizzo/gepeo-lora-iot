/**
 * @file    main.cpp
 * @brief   Main application for Wio-E5 LoRa (STM32WLE5JC)
 *          C++ refactored version with FreeRTOS
 */

#include "define.h"
#include "CUart.hpp"
#include "CDebug.hpp"
#include "CLoRa.hpp"
#include "CRfProtocol.hpp"
#include "CSettings.hpp"
#include "CI2C.hpp"
#include "vTaskLed.hpp"
#include "vTaskDotStar.hpp"
#include "vTaskLoRa.hpp"
#include "vTaskHtu21d.hpp"
#include "vTaskSettings.hpp"
#include "vTaskCmd.hpp"
#include "vTaskRfCmd.hpp"
#include "CBuzzer.hpp"
#include "CIP5306.hpp"
#include "CDotStar.hpp"
#include "CRelay.hpp"
#include "rf_messages.h"
#include "rf_types.h"

extern "C" {
#include "FreeRTOS.h"
#include "task.h"
void Error_Handler(void);
void xPortSysTickHandler(void);  /* FreeRTOS port function */
}

/*===========================================================================*/
/*                         Hardware Configuration                            */
/*===========================================================================*/

/* Debug UART configuration */
static const CUart::Config uartConfig = {
    .instance = DEBUG_UART_INSTANCE,
    .baudrate = DEBUG_UART_BAUDRATE,
    .pins = {
        .txPort = DEBUG_UART_TX_PORT,
        .txPin = DEBUG_UART_TX_PIN,
        .rxPort = DEBUG_UART_RX_PORT,
        .rxPin = DEBUG_UART_RX_PIN,
        .alternateFunction = DEBUG_UART_GPIO_AF
    }
};

/* Radio configuration */
static RadioConfig_t loraConfig = {
    .frequency = RF_FREQUENCY_HZ,
    .txPower = RF_TX_POWER_DBM,
    .sf = static_cast<LoRaSpreadingFactor_t>(RF_SPREADING_FACTOR),
    .bw = static_cast<LoRaBandwidth_t>(RF_BANDWIDTH),
    .cr = static_cast<LoRaCodingRate_t>(RF_CODING_RATE),
    .preambleLength = RF_PREAMBLE_LENGTH,
    .fixedLength = RF_FIXED_LENGTH,
    .payloadLength = RF_MAX_PAYLOAD_SIZE,
    .crcEnabled = RF_CRC_ENABLED,
    .invertIQ = RF_INVERT_IQ,
    .syncWord = RF_SYNC_WORD
};

/* I2C configuration */
static const I2CConfig_t i2cConfig = {
    .instance = I2C1,
    .frequency = I2C1_FREQUENCY_HZ,
    .sclPort = I2C1_SCL_PORT,
    .sclPin = I2C1_SCL_PIN,
    .sdaPort = I2C1_SDA_PORT,
    .sdaPin = I2C1_SDA_PIN,
    .alternateFunc = I2C1_GPIO_AF
};

/*===========================================================================*/
/*                              Global Objects                               */
/*===========================================================================*/

/* Debug UART instance */
static CUart s_debugUart(uartConfig);

/* I2C instance */
static CI2C s_i2c(i2cConfig);

/*===========================================================================*/
/*                         Private Function Prototypes                       */
/*===========================================================================*/

static void SystemClock_Config();
static void GPIO_Init();
static void ConfigBtn_Init();
static bool ConfigBtn_IsPressed();
static void LED_Toggle();
#if USB_DETECT_ENABLED
static void UsbDetect_Init();
static bool UsbDetect_IsConnected();
#endif


/*===========================================================================*/
/*                              Main Entry Point                             */
/*===========================================================================*/

int main()
{
    /* HAL initialization */
    HAL_Init();

    /* Startup delay for debugger/terminal */
    HAL_Delay(100);

    /* Keep debug enabled */
    DBGMCU->CR |= DBGMCU_CR_DBG_STOP | DBGMCU_CR_DBG_STANDBY;

    /* Configure system clock to 48 MHz */
    SystemClock_Config();

    /* Initialize GPIOs */
    GPIO_Init();
    ConfigBtn_Init();
#if USB_DETECT_ENABLED
    UsbDetect_Init();
#endif

    /* Initialize debug UART */
    if (s_debugUart.init() != ERR_OK) {
        while (1) { LED_Toggle(); HAL_Delay(50); }
    }

    /* Initialize debug singleton */
    DBG_INIT(&s_debugUart);

    DBG_PRINT("\r\n*** BOOT ***\r\n");

    /* Check config button state (PA3, active LOW) */
    bool configBtnPressed = ConfigBtn_IsPressed();

#if USB_DETECT_ENABLED
    bool usbConnected = UsbDetect_IsConnected();
    DBG_PRINTF("USB: %s\r\n", usbConnected ? "connected" : "battery");
#endif

    /* Initialize settings from flash */
    CSettings& settings = CSettings::getInstance();
    settings.init();
    settings.printDebug();

    /* Determine if we should enter config mode:
     * - Config button pressed at boot, OR
     * - Settings invalid
     */
    bool enterConfigMode = configBtnPressed || !settings.isValid();

    if (enterConfigMode) {
        if (!settings.isValid()) {
            DBG_PRINT("*** SETTINGS INVALID ***\r\n");
        }
        DBG_PRINT("*** ENTERING CONFIG MODE ***\r\n");

        /* Create LED task (config mode pattern) */
#if DOTSTAR_ENABLED
        if (vTaskDotStar_Create(true) == nullptr) {
            DBG_PRINT("DotStar task creation failed!\r\n");
            while (1) { HAL_Delay(100); }
        }
#elif LED_SIMPLE_ENABLED
        if (vTaskLed_Create(true) == nullptr) {
            DBG_PRINT("LED task creation failed!\r\n");
            while (1) { HAL_Delay(100); }
        }
#endif

        /* Create Settings task */
        if (vTaskSettings_Create(&s_debugUart) == nullptr) {
            DBG_PRINT("Settings task creation failed!\r\n");
            while (1) { HAL_Delay(100); }
        }

        DBG_PRINT("Starting scheduler (Config mode)...\r\n");
        vTaskStartScheduler();
        while (1) {}
    }

    /* Initialize LoRa - BEFORE LED task (required order) */
    CLoRa& lora = CLoRa::getInstance();
    if (!lora.init()) {
        DBG_PRINT("LoRa init FAIL\r\n");
        while (1) { LED_Toggle(); HAL_Delay(100); }
    }

    /* Configure LoRa parameters */
    if (!lora.setConfig(loraConfig)) {
        DBG_PRINT("LoRa config FAIL\r\n");
        while (1) { LED_Toggle(); HAL_Delay(200); }
    }

    DBG_PRINTF("LoRa: SF%d %luMHz\r\n",
               loraConfig.sf,
               loraConfig.frequency / 1000000UL);

    /* Normal operation - Create LED task (heartbeat pattern) */
#if DOTSTAR_ENABLED
    if (vTaskDotStar_Create(false) == nullptr) {
        DBG_PRINT("DotStar FAIL\r\n");
        while (1) { HAL_Delay(100); }
    }
#elif LED_SIMPLE_ENABLED
    if (vTaskLed_Create(false) == nullptr) {
        DBG_PRINT("LED FAIL\r\n");
        while (1) { HAL_Delay(100); }
    }
#endif

    /* Initialize RF Protocol */
    CRfProtocol& rfProto = CRfProtocol::getInstance();
    if (rfProto.init() != RF_PROTO_OK) {
        DBG_PRINT("RfProtocol FAIL\r\n");
        while (1) { LED_Toggle(); HAL_Delay(150); }
    }

#if BUZZER_ENABLED
    /* Initialize buzzer and play boot confirmation */
    CBuzzer& buzzer = CBuzzer::getInstance();
    if (buzzer.init()) {
        buzzer.playPatternBlocking(BeepPattern::BOOT_OK);
    }
#endif

#if IP5306_ENABLED
    /* Initialize IP5306 battery monitor (IP5306_CK: always-on, no KEY needed) */
    CIP5306::getInstance().init();
#endif

#if SENSOR_ENABLED
    /* Initialize door/window sensors with IRQ */
    SENSOR_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef sensorGpio{};
    sensorGpio.Mode = GPIO_MODE_IT_FALLING; /* IRQ on 1->0 transition */
    sensorGpio.Pull = GPIO_PULLUP;          /* Internal pull-up */
    sensorGpio.Speed = GPIO_SPEED_FREQ_LOW;

    /* PC0 - Sensor 0 */
    sensorGpio.Pin = SENSOR0_PIN;
    HAL_GPIO_Init(SENSOR0_PORT, &sensorGpio);

    /* PC1 - Sensor 1 */
    sensorGpio.Pin = SENSOR1_PIN;
    HAL_GPIO_Init(SENSOR1_PORT, &sensorGpio);

    /* Enable EXTI interrupts (priority 5 for FreeRTOS compatibility) */
    HAL_NVIC_SetPriority(EXTI0_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(EXTI0_IRQn);
    HAL_NVIC_SetPriority(EXTI1_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(EXTI1_IRQn);

    DBG_PRINT("Sensors OK\r\n");
#endif

#if RELAY_ENABLED
    /* Initialize bistable relay */
    CRelay::getInstance().init();
#endif

    /* Initialize I2C and HTU21D (only if tx_temp_interval configured) */
    uint16_t txTempInterval = settings.getTxTempIntervalMin();
    if (txTempInterval > 0) {
        if (!s_i2c.init()) {
            DBG_PRINT("I2C FAIL\r\n");
            /* Non-fatal - continue without HTU21D */
        } else {
            /* Initialize HTU21D with configured interval */
            if (vTaskHtu21d_Init(&s_i2c, txTempInterval)) {
                vTaskHtu21d_Create();
            }
        }
    }

    /* Create LoRa RX task */
    if (vTaskLoRa_Create() == nullptr) {
        DBG_PRINT("LoRa task FAIL\r\n");
        while (1) { HAL_Delay(100); }
    }

    /* Create RF Command handler task */
    if (vTaskRfCmd_Create() == nullptr) {
        DBG_PRINT("RfCmd task FAIL\r\n");
        while (1) { HAL_Delay(100); }
    }

    /* Create Command task (runtime commands via UART) */
    if (vTaskCmd_Create(&s_debugUart) == nullptr) {
        DBG_PRINT("Cmd task FAIL\r\n");
        while (1) { HAL_Delay(100); }
    }

    /* Start FreeRTOS scheduler */
    DBG_PRINT("Ready\r\n");
    vTaskStartScheduler();

    /* Should never reach here */
    DBG_PRINT("Scheduler failed!\r\n");
    while (1) {}
}

/*===========================================================================*/
/*                         System Clock Configuration                        */
/*===========================================================================*/

static void SystemClock_Config()
{
    RCC_OscInitTypeDef RCC_OscInitStruct{};
    RCC_ClkInitTypeDef RCC_ClkInitStruct{};

    /* Configure voltage scaling */
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    /* Enable HSE (32 MHz TCXO) */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_BYPASS_PWR;
    RCC_OscInitStruct.HSEDiv = RCC_HSE_DIV1;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV2;
    RCC_OscInitStruct.PLL.PLLN = 6;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
    RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
    RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;

    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
        Error_Handler();
    }

    /* Configure clocks */
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                  RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK) {
        Error_Handler();
    }
}

/*===========================================================================*/
/*                              GPIO Functions                               */
/*===========================================================================*/

static void GPIO_Init()
{
    GPIO_InitTypeDef GPIO_InitStruct{};

    LED_GPIO_CLK_ENABLE();

    /* Configure LED pin as output LOW (LED off - common cathode) */
    GPIO_InitStruct.Pin = LED_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_PORT, &GPIO_InitStruct);
    HAL_GPIO_WritePin(LED_PORT, LED_PIN, GPIO_PIN_RESET);
}

static void LED_Toggle()
{
#if LED_SIMPLE_ENABLED
    HAL_GPIO_TogglePin(LED_PORT, LED_PIN);
#endif
}

/*===========================================================================*/
/*                          Config Button Functions                          */
/*===========================================================================*/

static void ConfigBtn_Init()
{
    GPIO_InitTypeDef GPIO_InitStruct{};

    /* Enable clock */
    CONFIG_BTN_GPIO_CLK_ENABLE();

    /* Configure as input with pull-up */
    GPIO_InitStruct.Pin = CONFIG_BTN_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(CONFIG_BTN_PORT, &GPIO_InitStruct);
}

static bool ConfigBtn_IsPressed()
{
    /* Read button state with simple debounce */
    uint32_t pressed = 0;

    for (int i = 0; i < CONFIG_BTN_SAMPLE_COUNT; i++) {
        if (HAL_GPIO_ReadPin(CONFIG_BTN_PORT, CONFIG_BTN_PIN) == GPIO_PIN_RESET) {
            pressed++;
        }
        HAL_Delay(CONFIG_BTN_DEBOUNCE_MS / CONFIG_BTN_SAMPLE_COUNT);
    }

    /* Button is pressed if mostly LOW readings (active low) */
    return (pressed >= CONFIG_BTN_PRESS_THRESHOLD);
}

/*===========================================================================*/
/*                          USB Detection Functions                          */
/*===========================================================================*/

#if USB_DETECT_ENABLED
static void UsbDetect_Init()
{
    GPIO_InitTypeDef GPIO_InitStruct{};

    /* Enable clock */
    USB_DETECT_GPIO_CLK_ENABLE();

    /* Configure as input (no pull - external signal) */
    GPIO_InitStruct.Pin = USB_DETECT_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(USB_DETECT_PORT, &GPIO_InitStruct);
}

static bool UsbDetect_IsConnected()
{
#if USB_DETECT_ACTIVE_HIGH
    return (HAL_GPIO_ReadPin(USB_DETECT_PORT, USB_DETECT_PIN) == GPIO_PIN_SET);
#else
    return (HAL_GPIO_ReadPin(USB_DETECT_PORT, USB_DETECT_PIN) == GPIO_PIN_RESET);
#endif
}
#endif /* USB_DETECT_ENABLED */

/*===========================================================================*/
/*                    Interrupt Handlers (extern "C")                        */
/*===========================================================================*/

extern "C" {

void Error_Handler()
{
    __disable_irq();
    while (1) {
        LED_Toggle();
        for (volatile uint32_t i = 0; i < BUSY_WAIT_ERROR_HANDLER; i++);
    }
}

void SysTick_Handler()
{
    HAL_IncTick();

    /* FreeRTOS tick handler */
    if (xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED) {
        xPortSysTickHandler();
    }
}

void SUBGHZ_Radio_IRQHandler()
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;

    /* Disable NVIC for this IRQ */
    NVIC->ICER[1] = (1UL << 18);

    /* Clear EXTI pending bit */
    EXTI->PR2 = (1UL << 12);

    /* Notify LoRa task via FreeRTOS */
    TaskHandle_t loraTask = vTaskLoRa_GetHandle();
    if (loraTask != nullptr) {
        vTaskNotifyGiveFromISR(loraTask, &xHigherPriorityTaskWoken);
        portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
}

void SUBGHZSPI_IRQHandler()
{
    DBG_PRINT("\r\n!!! SUBGHZSPI_IRQ !!!\r\n");
    while (1) {
#if LED_SIMPLE_ENABLED
        LED_PORT->ODR ^= LED_PIN;
#endif
        for (volatile uint32_t i = 0; i < BUSY_WAIT_SUBGHZ_IRQ; i++);
    }
}

#if SENSOR_ENABLED
/* Debounce timestamps */
static volatile uint32_t s_exti0LastTick = 0;
static volatile uint32_t s_exti1LastTick = 0;

/**
 * @brief Send sensor event via RF (ISR-safe)
 * @param sensorId Sensor ID (0=PC0, 1=PC1)
 * @param state    Sensor state (0=inactive, 1=active)
 */
static void sendSensorEventFromISR(uint8_t sensorId, uint8_t state)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;

    RfMsgSensorEvent_t msg;
    msg.msgId = RF_MSG_SENSOR_EVENT;
    msg.sensorId = sensorId;
    msg.state = state;

    RfTxRequest_t req;
    req.dstAddr = CRfProtocol::getInstance().getMasterAddr();
    req.type = RF_PKT_TYPE_DATA;
    req.encrypt = true;
    req.dataLen = sizeof(RfMsgSensorEvent_t);
    memcpy(req.data, &msg, sizeof(RfMsgSensorEvent_t));

    CRfProtocol::getInstance().queueTxFromISR(&req, &xHigherPriorityTaskWoken);

    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

/* Sensor 0 (PC0) IRQ - Send event + Flash PURPLE */
void EXTI0_IRQHandler()
{
    __HAL_GPIO_EXTI_CLEAR_IT(SENSOR0_PIN);

    uint32_t now = HAL_GetTick();
    if ((now - s_exti0LastTick) < SENSOR_DEBOUNCE_MS) {
        return;  /* Ignore bounce */
    }
    s_exti0LastTick = now;

    DBG_PRINT("EXTI0\r\n");
    sendSensorEventFromISR(0, 1);  /* Sensor 0 active (falling edge = contact closed) */
    vTaskDotStar_Flash(CDotStar::Color::PURPLE, SENSOR_FLASH_DURATION_MS);
}

/* Sensor 1 (PC1) IRQ - Send event + Flash RED */
void EXTI1_IRQHandler()
{
    __HAL_GPIO_EXTI_CLEAR_IT(SENSOR1_PIN);

    uint32_t now = HAL_GetTick();
    if ((now - s_exti1LastTick) < SENSOR_DEBOUNCE_MS) {
        return;  /* Ignore bounce */
    }
    s_exti1LastTick = now;

    DBG_PRINT("EXTI1\r\n");
    sendSensorEventFromISR(1, 1);  /* Sensor 1 active (falling edge = contact closed) */
    vTaskDotStar_Flash(CDotStar::Color::RED, SENSOR_FLASH_DURATION_MS);
}
#endif /* SENSOR_ENABLED */

void HardFault_Handler()
{
    DBG_PRINT("\r\n!!! HARDFAULT !!!\r\n");
    while (1) {
#if LED_SIMPLE_ENABLED
        LED_PORT->ODR ^= LED_PIN;
#endif
        for (volatile uint32_t i = 0; i < BUSY_WAIT_HARDFAULT; i++);
    }
}

void MemManage_Handler()
{
    DBG_PRINT("\r\n!!! MEMMANAGE !!!\r\n");
    while (1) {
#if LED_SIMPLE_ENABLED
        LED_PORT->ODR ^= LED_PIN;
#endif
        for (volatile uint32_t i = 0; i < BUSY_WAIT_MEMMANAGE; i++);
    }
}

void BusFault_Handler()
{
    DBG_PRINT("\r\n!!! BUSFAULT !!!\r\n");
    while (1) {
#if LED_SIMPLE_ENABLED
        LED_PORT->ODR ^= LED_PIN;
#endif
        for (volatile uint32_t i = 0; i < BUSY_WAIT_BUSFAULT; i++);
    }
}

void UsageFault_Handler()
{
    DBG_PRINT("\r\n!!! USAGEFAULT !!!\r\n");
    while (1) {
#if LED_SIMPLE_ENABLED
        LED_PORT->ODR ^= LED_PIN;
#endif
        for (volatile uint32_t i = 0; i < BUSY_WAIT_USAGEFAULT; i++);
    }
}

/*===========================================================================*/
/*                    FreeRTOS Static Allocation Callbacks                   */
/*===========================================================================*/

/* Idle task static memory */
static StaticTask_t s_idleTaskTCB;
static StackType_t s_idleTaskStack[configMINIMAL_STACK_SIZE];

void vApplicationGetIdleTaskMemory(StaticTask_t** ppxIdleTaskTCBBuffer,
                                   StackType_t** ppxIdleTaskStackBuffer,
                                   uint32_t* pulIdleTaskStackSize)
{
    *ppxIdleTaskTCBBuffer = &s_idleTaskTCB;
    *ppxIdleTaskStackBuffer = s_idleTaskStack;
    *pulIdleTaskStackSize = configMINIMAL_STACK_SIZE;
}

/* Timer task static memory */
static StaticTask_t s_timerTaskTCB;
static StackType_t s_timerTaskStack[configTIMER_TASK_STACK_DEPTH];

void vApplicationGetTimerTaskMemory(StaticTask_t** ppxTimerTaskTCBBuffer,
                                    StackType_t** ppxTimerTaskStackBuffer,
                                    uint32_t* pulTimerTaskStackSize)
{
    *ppxTimerTaskTCBBuffer = &s_timerTaskTCB;
    *ppxTimerTaskStackBuffer = s_timerTaskStack;
    *pulTimerTaskStackSize = configTIMER_TASK_STACK_DEPTH;
}

/* Stack overflow hook */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char* pcTaskName)
{
    (void)xTask;
    (void)pcTaskName;
    DBG_PRINTF("\r\n!!! STACK OVERFLOW: %s !!!\r\n", pcTaskName);
    while (1) {
#if LED_SIMPLE_ENABLED
        LED_PORT->ODR ^= LED_PIN;
#endif
        for (volatile uint32_t i = 0; i < BUSY_WAIT_STACK_OVERFLOW; i++);
    }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t* file, uint32_t line)
{
    (void)file;
    (void)line;
    while (1) {}
}
#endif

} /* extern "C" */
