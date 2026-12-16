#ifndef __REGISTER_H__
#define __REGISTER_H__

#include <stdio.h>

#define READ  0U
#define WRITE 1U

#define R_ONLY 0U
#define W_ONLY 1U
#define R_W    2U

struct Register {
    uint8_t reg;
    uint8_t value;
    uint8_t rw_defined;
};

struct Internal_Memory {
    uint8_t count;
    struct Register *reg; /* Tableau alloue dynamiquement sur 'count' elements */
};

uint8_t Setup_Register(struct Internal_Memory *internal_reg, uint8_t reg, uint8_t default_value, uint8_t rw_defined);


#endif 