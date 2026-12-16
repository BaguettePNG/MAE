#include "ch32v00x.h"
#include "debug.h"
#include "ch32v00x_gpio.h"
#include "ch32v00x_rcc.h"
#include "ch32v00x_tim.h"
#include "ch32v00x_adc.h"
#include "ch32v00x_i2c.h"
#include "ch32v00x_misc.h"

#include "Register.h"

#define REG_COUNT               7
struct Internal_Memory Memory;

#define REG_MOTOR_ID            0x00   /* R   */
#define REG_CTRL_REG            0x01   /* R/W */
#define REG_PWM_DUTY_L          0x02   /* R/W */
#define REG_PWM_DUTY_H          0x03   /* R/W */
#define REG_CURRENT_L           0x04   /* R   */
#define REG_CURRENT_H           0x05   /* R   */
#define REG_STATUS              0x06   /* R   */

/* CTRL_REG bits */
#define CTRL_ENABLE             (1U << 0)   /* 1 = driver awake (nSLEEP high) */
#define CTRL_DIR                (1U << 1)   /* 0 = reverse, 1 = forward (PH pin) */
#define CTRL_MASK               (CTRL_ENABLE | CTRL_DIR)

/* STATUS bits */
#define STATUS_AWAKE            (1U << 0)
#define STATUS_DIR              (1U << 1)
#define STATUS_PWM_ACTIVE       (1U << 2)

uint8_t REGISTER[REG_COUNT] = {
    0x32, /* REG_MOTOR_ID   -> Default 0x32 R   */
    0x00, /* REG_CTRL_REG   -> Default 0x00 R/W */
    0x00, /* REG_PWM_DUTY_L -> Default 0x00 R/W */
    0x00, /* REG_PWM_DUTY_H -> Default 0x00 R/W */
    0x00, /* REG_CURRENT_L  -> Default 0x00 R   */
    0x00, /* REG_CURRENT_H  -> Default 0x00 R   */
    0x00  /* REG_STATUS     -> Default 0x00 R   */
};

/* ------------------------------------------------------------------------- */
/* Pins                                                                      */
/* ------------------------------------------------------------------------- */
#define SLEEP_PORT              GPIOC
#define SLEEP_PIN               GPIO_Pin_4   /* PC4 -> nSLEEP */

#define PWM_PORT                GPIOD
#define PWM_EN_PIN              GPIO_Pin_4   /* PD4 -> EN  (TIM2_CH1)  "PWM+" */
#define PWM_DIR_PIN             GPIO_Pin_5   /* PD5 -> PH  (direction) "PWM-" */

#define CURRENT_PORT            GPIOD
#define CURRENT_PIN             GPIO_Pin_6   /* PD6 -> IPROPI (ADC ch6) */
#define CURRENT_ADC_CHANNEL     ADC_Channel_6

/* ------------------------------------------------------------------------- */
/* PWM settings: 48 MHz / (PSC+1) / (ARR+1) = 24 kHz, 1000 steps             */
/* ------------------------------------------------------------------------- */
#define PWM_PSC                 1
#define PWM_ARR                 999
#define PWM_MAX_DUTY            (PWM_ARR + 1)   /* 1000 = 100 % */

/* ------------------------------------------------------------------------- */
/* ADC settings:                                                             */
/* ------------------------------------------------------------------------- */
/* Current is reported in mA.
 * DRV8876: IPROPI = 1575 uA/A  ->  V = I * 1575e-6 * 1500 ohm = 2.3625 V/A
 * ADC 10 bit, Vref = 3.3 V  ->  mA = adc * 3300 / 1023 / 2.3625 = adc * 1.3655 */
#define ADC_TO_MA(x)            (((uint32_t)(x) * 13655UL) / 10000UL)

/* ------------------------------------------------------------------------- */
/* PWM (TIM2_CH1 on PD4 = EN) + direction (PD5 = PH) + nSLEEP (PC4)          */
/* ------------------------------------------------------------------------- */
void PWM_init(void)
{
    GPIO_InitTypeDef        GPIO_InitStructure = {0};
    TIM_TimeBaseInitTypeDef TIM_BaseStructure  = {0};
    TIM_OCInitTypeDef       TIM_OCStructure    = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC | RCC_APB2Periph_GPIOD | RCC_APB2Periph_AFIO, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

    /* nSLEEP: start LOW (driver asleep, outputs Hi-Z) before enabling the pin
     * as output. Note R102 pulls it high while the MCU is booting. */
    GPIO_WriteBit(SLEEP_PORT, SLEEP_PIN, Bit_RESET);
    GPIO_InitStructure.GPIO_Pin   = SLEEP_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_10MHz;
    GPIO_Init(SLEEP_PORT, &GPIO_InitStructure);

    /* Direction pin (PH) */
    GPIO_WriteBit(PWM_PORT, PWM_DIR_PIN, Bit_RESET);
    GPIO_InitStructure.GPIO_Pin = PWM_DIR_PIN;
    GPIO_Init(PWM_PORT, &GPIO_InitStructure);

    /* PWM pin (EN) = TIM2_CH1 alternate function push-pull */
    GPIO_InitStructure.GPIO_Pin  = PWM_EN_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(PWM_PORT, &GPIO_InitStructure);

    TIM_BaseStructure.TIM_Period        = PWM_ARR;
    TIM_BaseStructure.TIM_Prescaler     = PWM_PSC;
    TIM_BaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_BaseStructure.TIM_CounterMode   = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM2, &TIM_BaseStructure);

    TIM_OCStructure.TIM_OCMode      = TIM_OCMode_PWM1;
    TIM_OCStructure.TIM_OutputState = TIM_OutputState_Enable;
    TIM_OCStructure.TIM_Pulse       = 0;
    TIM_OCStructure.TIM_OCPolarity  = TIM_OCPolarity_High;
    TIM_OC1Init(TIM2, &TIM_OCStructure);

    TIM_OC1PreloadConfig(TIM2, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM2, ENABLE);
    TIM_Cmd(TIM2, ENABLE);
}

/* duty: 0 .. PWM_MAX_DUTY (1000 = 100 %) */
void PWM_set_duty(uint16_t duty)
{
    if (duty > PWM_MAX_DUTY)
    {
        duty = PWM_MAX_DUTY;
    }
    TIM_SetCompare1(TIM2, duty);
}

<<<<<<< HEAD
/* Apply CTRL_REG / PWM_DUTY registers to the hardware (main loop only) */
static void Motor_Apply(void)
{
    uint8_t  ctrl = REGISTER[REG_CTRL_REG];
    uint16_t duty = ((uint16_t)REGISTER[REG_PWM_DUTY_H] << 8) | REGISTER[REG_PWM_DUTY_L];
    uint8_t  status = 0;

    GPIO_WriteBit(PWM_PORT, PWM_DIR_PIN, (ctrl & CTRL_DIR) ? Bit_SET : Bit_RESET);

    if (ctrl & CTRL_ENABLE)
    {
        if (GPIO_ReadOutputDataBit(SLEEP_PORT, SLEEP_PIN) == Bit_RESET)
        {
            GPIO_WriteBit(SLEEP_PORT, SLEEP_PIN, Bit_SET);  /* wake driver */
            Delay_Ms(2);                                    /* tWAKE ~1 ms */
        }
        PWM_set_duty(duty);
        status |= STATUS_AWAKE;
        if (duty > 0)
        {
            status |= STATUS_PWM_ACTIVE;
        }
    }
    else
    {
        PWM_set_duty(0);
        GPIO_WriteBit(SLEEP_PORT, SLEEP_PIN, Bit_RESET);    /* sleep driver */
    }

    if (ctrl & CTRL_DIR)
    {
        status |= STATUS_DIR;
    }
    REGISTER[REG_STATUS] = status;
}

=======
>>>>>>> 0a7b89e (Update)
/* ------------------------------------------------------------------------- */
/* ADC: motor current on PD6 (A6)                                            */
/* ------------------------------------------------------------------------- */
void MAE_ADC_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure = {0};
    ADC_InitTypeDef  ADC_InitStructure  = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOD | RCC_APB2Periph_ADC1, ENABLE);
    RCC_ADCCLKConfig(RCC_PCLK2_Div8);                  /* 48 MHz / 8 = 6 MHz */

    GPIO_InitStructure.GPIO_Pin  = CURRENT_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AIN;
    GPIO_Init(CURRENT_PORT, &GPIO_InitStructure);

    ADC_DeInit(ADC1);
    ADC_InitStructure.ADC_Mode               = ADC_Mode_Independent;
    ADC_InitStructure.ADC_ScanConvMode       = DISABLE;
    ADC_InitStructure.ADC_ContinuousConvMode = DISABLE;
    ADC_InitStructure.ADC_ExternalTrigConv   = ADC_ExternalTrigConv_None;
    ADC_InitStructure.ADC_DataAlign          = ADC_DataAlign_Right;
    ADC_InitStructure.ADC_NbrOfChannel       = 1;
    ADC_Init(ADC1, &ADC_InitStructure);

    ADC_Cmd(ADC1, ENABLE);

    ADC_ResetCalibration(ADC1);
    while (ADC_GetResetCalibrationStatus(ADC1));
    ADC_StartCalibration(ADC1);
    while (ADC_GetCalibrationStatus(ADC1));
}

static uint16_t ADC_Read_Current_Raw(void)
{
    ADC_RegularChannelConfig(ADC1, CURRENT_ADC_CHANNEL, 1, ADC_SampleTime_241Cycles);
    ADC_SoftwareStartConvCmd(ADC1, ENABLE);
    while (!ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC));
    return ADC_GetConversionValue(ADC1);
}

/* Average 16 samples (current is chopped by the PWM) and store in mA */
static void Current_Update(void)
{
    uint32_t sum = 0;
    uint8_t  i;

    for (i = 0; i < 16; i++)
    {
        sum += ADC_Read_Current_Raw();
    }

    uint16_t ma = (uint16_t)ADC_TO_MA(sum >> 4);

    REGISTER[REG_CURRENT_L] = (uint8_t)(ma & 0xFF);
    REGISTER[REG_CURRENT_H] = (uint8_t)(ma >> 8);
}

/* ------------------------------------------------------------------------- */
/* Main setup                                                                */
/* ------------------------------------------------------------------------- */

void Setup()
{
    /* Init Time */
    SystemCoreClockUpdate();
    Delay_Init();

    /* Memory initialization */
    Memory.count = REG_COUNT;
    Memory.reg = REGISTER;

    Setup_Register(&Memory, REG_MOTOR_ID, 0x32, R_ONLY);   /* REG_MOTOR_ID */
    Setup_Register(&Memory, REG_CTRL_REG, 0x00, R_W);      /* REG_CTRL_REG */
    Setup_Register(&Memory, REG_PWM_DUTY_L, 0x00, R_W);      /* REG_PWM_DUTY_L */
    Setup_Register(&Memory, REG_PWM_DUTY_H, 0x00, R_W);      /* REG_PWM_DUTY_H */
    Setup_Register(&Memory, REG_CURRENT_L, 0x00, R_ONLY);   /* REG_CURRENT_L */
    Setup_Register(&Memory, REG_CURRENT_H, 0x00, R_ONLY);   /* REG_CURRENT_H */
    Setup_Register(&Memory, REG_STATUS, 0x00, R_ONLY);   /* REG_STATUS */

    /* Initialize I2C */
    I2C1_Init(100000, 0x10); 

    /* Init PWM */
    PWM_init();

    /* Init ADC */
    MAE_ADC_Init();
}

/* ------------------------------------------------------------------------- */
int main(void)
{
    Setup();

<<<<<<< HEAD
    while (1)
    {
        if (regs_dirty)
        {
            regs_dirty = 0;
            Motor_Apply();
        }

        Current_Update();
        Delay_Ms(1);
=======
    /* Réveille le driver (nSLEEP -> HIGH) */
    GPIO_WriteBit(SLEEP_PORT, SLEEP_PIN, Bit_SET);
    Delay_Ms(2);

    /* Sens horaire / avant (PH -> HIGH si besoin) */
    GPIO_WriteBit(PWM_PORT, PWM_DIR_PIN, Bit_SET);

    while (1)
    {
        

        if(CTRL_ENABLE) 
        {
            for (int i = 0; i <= PWM_MAX_DUTY; i += 100)
            {
                PWM_set_duty((uint16_t)i);
                Current_Update();
                Delay_Ms(500);
            }
        }
>>>>>>> 0a7b89e (Update)
    }
}