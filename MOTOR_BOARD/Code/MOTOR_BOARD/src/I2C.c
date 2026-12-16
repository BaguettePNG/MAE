#include "I2C.h"


void I2C1_EV_IRQHandler(void)
{
    uint16_t star1 = I2C1->STAR1;

    if (star1 & STAR1_ADDR)
    {
        uint16_t star2 = I2C1->STAR2;          /* STAR1 then STAR2 read clears ADDR */
        is_tx      = (star2 & STAR2_TRA) ? 1 : 0;
        first_byte = is_tx ? 0 : 1;            /* write: first byte = register addr */
        return;                                /* RXNE/TXE will re-trigger the IRQ  */
    }

    if (star1 & STAR1_RXNE)
    {
        uint8_t data = (uint8_t)I2C1->DATAR;
        if (first_byte)
        {
            reg_ptr    = data;
            first_byte = 0;
        }
        else
        {
            Register_Write(reg_ptr, data);
            reg_ptr++;
        }
    }
    else if ((star1 & STAR1_TXE) && is_tx)
    {
        I2C1->DATAR = Register_Read(reg_ptr);
        reg_ptr++;
    }

    if (star1 & STAR1_STOPF)
    {
        I2C1->CTLR1 = I2C1->CTLR1;             /* write CTLR1 to clear STOPF */
    }
}

void I2C1_ER_IRQHandler(void)
{
    /* Clear BERR / ARLO / AF / OVR (AF = master NACK after last byte read) */
    I2C1->STAR1 &= (uint16_t)~STAR1_ERR_MASK;
}

void I2C1_Init(uint32_t clock_speed, uint8_t address)
{
    GPIO_InitTypeDef  GPIO_InitStructure  = {0};
    I2C_InitTypeDef   I2C_InitStructure   = {0};
    NVIC_InitTypeDef  NVIC_InitStructure  = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC | RCC_APB2Periph_AFIO, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_I2C1, ENABLE);

    GPIO_InitStructure.GPIO_Pin   = I2C_PINS_MASK;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_OD;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_10MHz;
    GPIO_Init(I2C_BUS_PORT, &GPIO_InitStructure);

    I2C_InitStructure.I2C_ClockSpeed          = clock_speed;
    I2C_InitStructure.I2C_Mode                = I2C_Mode_I2C;
    I2C_InitStructure.I2C_DutyCycle           = I2C_DutyCycle_2;
    I2C_InitStructure.I2C_OwnAddress1         = (address << 1);
    I2C_InitStructure.I2C_Ack                 = I2C_Ack_Enable;
    I2C_InitStructure.I2C_AcknowledgedAddress = I2C_AcknowledgedAddress_7bit;
    I2C_Init(I2C1, &I2C_InitStructure);

    I2C_ITConfig(I2C1, I2C_IT_EVT | I2C_IT_BUF | I2C_IT_ERR, ENABLE);

    NVIC_InitStructure.NVIC_IRQChannel                   = I2C1_EV_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    NVIC_InitStructure.NVIC_IRQChannel                   = I2C1_ER_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 1;
    NVIC_Init(&NVIC_InitStructure);

    I2C_Cmd(I2C1, ENABLE);
    I2C_AcknowledgeConfig(I2C1, ENABLE);
}