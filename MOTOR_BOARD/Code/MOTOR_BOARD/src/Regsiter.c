#include "Register.h"


uint8_t Setup_Register(struct Internal_Memory *internal_reg, uint8_t reg, uint8_t default_value, uint8_t rw_defined)
{
    internal_reg->reg[reg].value = default_value;
    internal_reg->reg[reg].rw_defined = rw_defined;

    return 1; /* Success */
}

uint8_t Register_Read(struct Internal_Memory *internal_reg, uint8_t reg, uint8_t rw_defined)
{
    if (rw_defined == R_ONLY || rw_defined == R_W) 
    {
        return internal_reg->reg[reg].value;
    } 
    else 
    {
        return 0x00; /* Return 0 if not readable */
    }
}

void Register_Write(struct Internal_Memory *internal_reg, uint8_t reg, uint8_t value, uint8_t rw_defined)
{
    if (rw_defined == R_ONLY || rw_defined == R_W) 
    {
        internal_reg->reg[reg].value = value;
    } 
}
