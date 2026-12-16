#ifndef __I2C_H__
#define __I2C_H__

#include "ch32v00x.h"
#include "debug.h"
#include "ch32v00x_gpio.h"
#include "ch32v00x_rcc.h"
#include "ch32v00x_tim.h"
#include "ch32v00x_adc.h"
#include "ch32v00x_i2c.h"
#include "ch32v00x_misc.h"


#include <stdio.h>


/* I2C bus configuration */
#define I2C_BUS_PORT            GPIOC
#define I2C_SDA_PIN             GPIO_Pin_1   /* PC1 */
#define I2C_SCL_PIN             GPIO_Pin_2   /* PC2 */
#define I2C_PINS_MASK           (I2C_SDA_PIN | I2C_SCL_PIN)

/* Raw status-flag masks (kept local so we don't depend on header names) */
#define STAR1_ADDR              0x0002
#define STAR1_STOPF             0x0010
#define STAR1_RXNE              0x0040
#define STAR1_TXE               0x0080
#define STAR1_ERR_MASK          0x0F00       /* BERR | ARLO | AF | OVR */
#define STAR2_TRA               0x0004

/* Global variables for I2C handling */
static volatile uint8_t regs_dirty   = 0;  /* set by I2C write, handled in main */
static volatile uint8_t reg_ptr      = 0;  /* current register pointer */
static volatile uint8_t first_byte   = 0;  /* next received byte = register address */
static volatile uint8_t is_tx        = 0;  /* master is reading from us */
static volatile uint8_t current_h_latch = 0; /* keeps L/H coherent on 16-bit read */

void I2C1_Init(uint32_t clock_speed, uint8_t address);


void I2C1_EV_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void I2C1_ER_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));


#endif