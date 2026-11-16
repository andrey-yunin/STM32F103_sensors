/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2026 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

#include "app_config.h"
#include "app_flash.h"
#include "app_safety.h"
#include "app_queues.h"
#include "tasks/task_can_handler.h"
#include "tasks/task_dispatcher.h"
#include "tasks/task_sensor_controller.h"
#include "tasks/task_watchdog.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
CAN_HandleTypeDef hcan;

IWDG_HandleTypeDef hiwdg;

/* Definitions for task_can_handle */
osThreadId_t task_can_handleHandle;
const osThreadAttr_t task_can_handle_attributes = { .name = "task_can_handle",
		.stack_size = 256 * 4, .priority = (osPriority_t) osPriorityHigh, };
/* Definitions for task_watchdog */
osThreadId_t task_watchdogHandle;
const osThreadAttr_t task_watchdog_attributes = { .name = "task_watchdog",
		.stack_size = 128 * 4, .priority = (osPriority_t) osPriorityRealtime, };
/* Definitions for task_dispatcher */
osThreadId_t task_dispatcherHandle;
const osThreadAttr_t task_dispatcher_attributes = { .name = "task_dispatcher",
		.stack_size = 256 * 4, .priority = (osPriority_t) osPriorityNormal, };
/* Definitions for task_sensor */
osThreadId_t task_sensorHandle;
const osThreadAttr_t task_sensor_attributes = { .name = "task_sensor",
		.stack_size = 384 * 4, .priority = (osPriority_t) osPriorityNormal, };
/* USER CODE BEGIN PV */
/*
 * Снимок причины последнего запуска для диагностики через ST-Link.
 * Заполняется один раз в main до HAL_Init; затем приложение его не меняет.
 * Это RAM-снимок текущего запуска, а не журнал предыдущих сбросов.
 */
volatile uint32_t g_app_reset_csr = 0U;

// --- Очереди общего CAN-каркаса ---
/*
 * Определения handles, объявленных в app_queues.h.
 * Очереди создаются до запуска задач.
 */
osMessageQueueId_t can_rx_queueHandle;
osMessageQueueId_t can_tx_queueHandle;
osMessageQueueId_t dispatcher_queueHandle;
osMessageQueueId_t sensor_queueHandle;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_CAN_Init(void);
static void MX_IWDG_Init(void);
void start_task_can_handler(void *argument);
void start_task_watchdog(void *argument);
void start_task_dispatcher(void *argument);
void start_task_sensor(void *argument);

/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void) {

	/* USER CODE BEGIN 1 */

	/*
	 * Сначала сохраняем RCC_CSR, затем очищаем sticky-флаги reset.
	 * Следующий запуск получит признаки нового сброса без накопленных старых.
	 * Снимок читается отладчиком без остановки CPU; Flash и RTOS не используются.
	 */
	g_app_reset_csr = RCC->CSR;
	__HAL_RCC_CLEAR_RESET_FLAGS();

	/* USER CODE END 1 */

	/* MCU Configuration--------------------------------------------------------*/

	/* Reset of all peripherals, Initializes the Flash interface and the Systick. */
	HAL_Init();

	/* USER CODE BEGIN Init */

	/* USER CODE END Init */

	/* Configure the system clock */
	SystemClock_Config();

	/* USER CODE BEGIN SysInit */

	/* USER CODE END SysInit */

	/* Initialize all configured peripherals */
	MX_GPIO_Init();
	MX_CAN_Init();
	MX_IWDG_Init();
	/* USER CODE BEGIN 2 */

	/* USER CODE END 2 */

	/* Init scheduler */
	osKernelInitialize();

	/* USER CODE BEGIN RTOS_MUTEX */
	/* add mutexes, ... */

	// --- Инициализация конфигурации платы ---
	/*
	 * Ядро RTOS уже инициализировано, задачи ещё не запущены.
	 * Создаём mutex и загружаем проверенную конфигурацию в RAM.
	 * При недостоверной записи используем заводской NodeID 0x90.
	 * Flash при инициализации не изменяется.
	 */
	AppConfig_Init();

	/* USER CODE END RTOS_MUTEX */

	/* USER CODE BEGIN RTOS_SEMAPHORES */
	/* add semaphores, ... */
	/* USER CODE END RTOS_SEMAPHORES */

	/* USER CODE BEGIN RTOS_TIMERS */
	/* start timers, add new ones, ... */
	/* USER CODE END RTOS_TIMERS */

	/* USER CODE BEGIN RTOS_QUEUES */
	/* add queues, ... */

	// --- Создание очередей CAN и Dispatcher ---
	/*
	 * Очереди хранят копии сообщений, а не указатели.
	 * При отказе создания любой очереди запуск прекращается.
	 */
	can_rx_queueHandle = osMessageQueueNew(CAN_RX_QUEUE_LEN,
			sizeof(CanRxFrame_t), NULL);

	can_tx_queueHandle = osMessageQueueNew(CAN_TX_QUEUE_LEN,
			sizeof(CanTxFrame_t), NULL);

	dispatcher_queueHandle = osMessageQueueNew(DISPATCHER_QUEUE_LEN,
			sizeof(ParsedCanCommand_t), NULL);

	sensor_queueHandle = osMessageQueueNew(SENSOR_QUEUE_LEN,
			sizeof(SensorCommand_t),
			NULL);

	if ((can_rx_queueHandle == NULL) || (can_tx_queueHandle == NULL)
			|| (dispatcher_queueHandle == NULL)
			|| (sensor_queueHandle == NULL)) {
		Error_Handler();
	}
	/* USER CODE END RTOS_QUEUES */

	/* Create the thread(s) */
	/* creation of task_can_handle */
	task_can_handleHandle = osThreadNew(start_task_can_handler, NULL,
			&task_can_handle_attributes);

	/* creation of task_watchdog */
	task_watchdogHandle = osThreadNew(start_task_watchdog, NULL,
			&task_watchdog_attributes);

	/* creation of task_dispatcher */
	task_dispatcherHandle = osThreadNew(start_task_dispatcher, NULL,
			&task_dispatcher_attributes);

	/* creation of task_sensor */
	task_sensorHandle = osThreadNew(start_task_sensor, NULL,
			&task_sensor_attributes);

	/* USER CODE BEGIN RTOS_THREADS */
	/* add threads, ... */
	// --- Проверка создания задач каркаса ---
	/*
	 * Проверяем все четыре Cube-задачи до запуска планировщика.
	 * Наличие handle подтверждает создание задачи,
	 * но не готовность её прикладной реализации.
	 */
	if ((task_can_handleHandle == NULL) || (task_watchdogHandle == NULL)
			|| (task_dispatcherHandle == NULL) || (task_sensorHandle == NULL)) {
		Error_Handler();
	}
	/* USER CODE END RTOS_THREADS */

	/* USER CODE BEGIN RTOS_EVENTS */
	/* add events, ... */
	/* USER CODE END RTOS_EVENTS */

	/* Start scheduler */
	osKernelStart();

	/* We should never get here as control is now taken by the scheduler */

	/* Infinite loop */
	/* USER CODE BEGIN WHILE */
	while (1) {
		/* USER CODE END WHILE */

		/* USER CODE BEGIN 3 */
	}
	/* USER CODE END 3 */
}

/**
 * @brief System Clock Configuration
 * @retval None
 */
void SystemClock_Config(void) {
	RCC_OscInitTypeDef RCC_OscInitStruct = { 0 };
	RCC_ClkInitTypeDef RCC_ClkInitStruct = { 0 };

	/** Initializes the RCC Oscillators according to the specified parameters
	 * in the RCC_OscInitTypeDef structure.
	 */
	RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI
			| RCC_OSCILLATORTYPE_LSI;
	RCC_OscInitStruct.HSIState = RCC_HSI_ON;
	RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
	RCC_OscInitStruct.LSIState = RCC_LSI_ON;
	RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
	RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI_DIV2;
	RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL16;
	if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
		Error_Handler();
	}

	/** Initializes the CPU, AHB and APB buses clocks
	 */
	RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
			| RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
	RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
	RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
	RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
	RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

	if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK) {
		Error_Handler();
	}
}

/**
 * @brief CAN Initialization Function
 * @param None
 * @retval None
 */
static void MX_CAN_Init(void) {

	/* USER CODE BEGIN CAN_Init 0 */

	/* USER CODE END CAN_Init 0 */

	/* USER CODE BEGIN CAN_Init 1 */

	/* USER CODE END CAN_Init 1 */
	hcan.Instance = CAN1;
	hcan.Init.Prescaler = 2;
	hcan.Init.Mode = CAN_MODE_NORMAL;
	hcan.Init.SyncJumpWidth = CAN_SJW_1TQ;
	hcan.Init.TimeSeg1 = CAN_BS1_11TQ;
	hcan.Init.TimeSeg2 = CAN_BS2_4TQ;
	hcan.Init.TimeTriggeredMode = DISABLE;
	hcan.Init.AutoBusOff = DISABLE;
	hcan.Init.AutoWakeUp = DISABLE;
	hcan.Init.AutoRetransmission = ENABLE;
	hcan.Init.ReceiveFifoLocked = DISABLE;
	hcan.Init.TransmitFifoPriority = ENABLE;
	if (HAL_CAN_Init(&hcan) != HAL_OK) {
		Error_Handler();
	}
	/* USER CODE BEGIN CAN_Init 2 */

	/* USER CODE END CAN_Init 2 */

}

/**
 * @brief IWDG Initialization Function
 * @param None
 * @retval None
 */
static void MX_IWDG_Init(void) {

	/* USER CODE BEGIN IWDG_Init 0 */

	/* USER CODE END IWDG_Init 0 */

	/* USER CODE BEGIN IWDG_Init 1 */

	/* USER CODE END IWDG_Init 1 */
	hiwdg.Instance = IWDG;
	hiwdg.Init.Prescaler = IWDG_PRESCALER_256;
	hiwdg.Init.Reload = 624;
	if (HAL_IWDG_Init(&hiwdg) != HAL_OK) {
		Error_Handler();
	}
	/* USER CODE BEGIN IWDG_Init 2 */

	/* USER CODE END IWDG_Init 2 */

}

/**
 * @brief GPIO Initialization Function
 * @param None
 * @retval None
 */
static void MX_GPIO_Init(void) {
	GPIO_InitTypeDef GPIO_InitStruct = { 0 };
	/* USER CODE BEGIN MX_GPIO_Init_1 */

	/* USER CODE END MX_GPIO_Init_1 */

	/* GPIO Ports Clock Enable */
	__HAL_RCC_GPIOA_CLK_ENABLE();
	__HAL_RCC_GPIOB_CLK_ENABLE();

	/*Configure GPIO pin Output Level */
	HAL_GPIO_WritePin(GPIOB, LED_work_Pin | LED_CAN_Pin | STB_Pin,
			GPIO_PIN_RESET);

	/*Configure GPIO pins : Opt_sens_1_Pin Opt_sens_2_Pin Opt_sens_3_Pin Opt_sens_4_Pin
	 Opt_sens_7_Pin Opt_sens_8_Pin Opt_sens_9_Pin Opt_sens_10_Pin
	 Opt_sens_11_Pin Opt_sens_12_Pin */
	GPIO_InitStruct.Pin = Opt_sens_1_Pin | Opt_sens_2_Pin | Opt_sens_3_Pin
			| Opt_sens_4_Pin | Opt_sens_7_Pin | Opt_sens_8_Pin | Opt_sens_9_Pin
			| Opt_sens_10_Pin | Opt_sens_11_Pin | Opt_sens_12_Pin;
	GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
	GPIO_InitStruct.Pull = GPIO_NOPULL;
	HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

	/*Configure GPIO pins : Opt_sens_5_Pin Opt_sens_6_Pin */
	GPIO_InitStruct.Pin = Opt_sens_5_Pin | Opt_sens_6_Pin;
	GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING_FALLING;
	GPIO_InitStruct.Pull = GPIO_NOPULL;
	HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

	/*Configure GPIO pins : Opt_sens_13_Pin Opt_sens_14_Pin Opt_sens_15_Pin Opt_sens_16_Pin
	 Opt_sens_17_Pin Opt_sens_18_Pin Sens_water_Pin Sens_drain_Pin */
	GPIO_InitStruct.Pin = Opt_sens_13_Pin | Opt_sens_14_Pin | Opt_sens_15_Pin
			| Opt_sens_16_Pin | Opt_sens_17_Pin | Opt_sens_18_Pin
			| Sens_water_Pin | Sens_drain_Pin;
	GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
	GPIO_InitStruct.Pull = GPIO_NOPULL;
	HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

	/*Configure GPIO pins : LED_work_Pin LED_CAN_Pin STB_Pin */
	GPIO_InitStruct.Pin = LED_work_Pin | LED_CAN_Pin | STB_Pin;
	GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
	GPIO_InitStruct.Pull = GPIO_NOPULL;
	GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
	HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

	/* EXTI interrupt init*/
	HAL_NVIC_SetPriority(EXTI4_IRQn, 5, 0);
	HAL_NVIC_EnableIRQ(EXTI4_IRQn);

	HAL_NVIC_SetPriority(EXTI9_5_IRQn, 5, 0);
	HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);

	/* USER CODE BEGIN MX_GPIO_Init_2 */

	/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/* USER CODE BEGIN Header_start_task_can_handler */
/**
 * @brief  Function implementing the task_can_handle thread.
 * @param  argument: Not used
 * @retval None
 */
/* USER CODE END Header_start_task_can_handler */
void start_task_can_handler(void *argument) {
	/* USER CODE BEGIN 5 */

	// --- Запуск прикладного CAN transport ---
	/*
	 * Конфигурация и очереди подготовлены до старта планировщика.
	 * Прикладная функция содержит собственный бесконечный цикл.
	 */
	app_start_task_can_handler(argument);
	/* Infinite loop */
	for (;;) {
		osDelay(1);
	}
	/* USER CODE END 5 */
}

/* USER CODE BEGIN Header_start_task_watchdog */
/**
 * @brief Function implementing the task_watchdog thread.
 * @param argument: Not used
 * @retval None
 */
/* USER CODE END Header_start_task_watchdog */
void start_task_watchdog(void *argument) {
	/* USER CODE BEGIN start_task_watchdog */
	/* Supervisor контролирует прогресс задач и обслуживает IWDG. */
	app_start_task_watchdog(argument);
	/* Infinite loop */
	for (;;) {
		osDelay(1);
	}
	/* USER CODE END start_task_watchdog */
}

/* USER CODE BEGIN Header_start_task_dispatcher */
/**
 * @brief Function implementing the task_dispatcher thread.
 * @param argument: Not used
 * @retval None
 */
/* USER CODE END Header_start_task_dispatcher */
void start_task_dispatcher(void *argument) {
	/* USER CODE BEGIN start_task_dispatcher */
	/* Очередь, сервисы и heartbeat обслуживает прикладной Dispatcher. */
	app_start_task_dispatcher(argument);
	/* Infinite loop */
	for (;;) {
		osDelay(1);
	}
	/* USER CODE END start_task_dispatcher */
}

/* USER CODE BEGIN Header_start_task_sensor */
/**
 * @brief Function implementing the task_sensor thread.
 * @param argument: Not used
 * @retval None
 */
/* USER CODE END Header_start_task_sensor */
void start_task_sensor(void *argument) {
	/* USER CODE BEGIN start_task_sensor */
	/* Прикладной цикл обслуживает команды и heartbeat Sensor. */
	app_start_task_sensor(argument);
	/* Infinite loop */
	for (;;) {
		osDelay(1);
	}
	/* USER CODE END start_task_sensor */
}

/**
 * @brief  Period elapsed callback in non blocking mode
 * @note   This function is called  when TIM4 interrupt took place, inside
 * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
 * a global variable "uwTick" used as application time base.
 * @param  htim : TIM handle
 * @retval None
 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim) {
	/* USER CODE BEGIN Callback 0 */

	/* USER CODE END Callback 0 */
	if (htim->Instance == TIM4) {
		HAL_IncTick();
	}
	/* USER CODE BEGIN Callback 1 */

	/* USER CODE END Callback 1 */
}

/**
 * @brief  This function is executed in case of error occurrence.
 * @retval None
 */
void Error_Handler(void) {
	/* USER CODE BEGIN Error_Handler_Debug */
	/* User can add his own implementation to report the HAL error return state */
	__disable_irq();
	AppSafety_AllOff();
	while (1) {
	}
	/* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
