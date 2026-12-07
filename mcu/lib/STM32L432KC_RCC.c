// STM32L432KC_RCC.c
// Source code for RCC functions

#include "STM32L432KC_RCC.h"

void configurePLL(void) {
   // Set clock to 80 MHz from MSI (4 MHz after reset)
   // Output freq = (src_clk) / M * N / R
   // (4 MHz) / 1 * 40 / 2 = 80 MHz
   // M: 1, N: 40, R: 2
   // The VCO input (src_clk / M) must be 4 to 16 MHz and the VCO output
   // (input * N) 64 to 344 MHz: here 4 MHz and 160 MHz. The course lib used
   // M = 2, N = 80, which works but puts the VCO input at 2 MHz.

   RCC->CR &= ~RCC_CR_PLLON;              // Turn off PLL
   while (RCC->CR & RCC_CR_PLLRDY);       // Wait till PLL is unlocked (e.g., off)

   // Load configuration: clear each field, then set it
   RCC->PLLCFGR &= ~(RCC_PLLCFGR_PLLSRC | RCC_PLLCFGR_PLLM | RCC_PLLCFGR_PLLN | RCC_PLLCFGR_PLLR);
   RCC->PLLCFGR |= _VAL2FLD(RCC_PLLCFGR_PLLSRC, RCC_PLLCFGR_PLLSRC_MSI);
   RCC->PLLCFGR |= _VAL2FLD(RCC_PLLCFGR_PLLM, 0b000); // M = 1
   RCC->PLLCFGR |= _VAL2FLD(RCC_PLLCFGR_PLLN, 40);    // N = 40
   RCC->PLLCFGR |= _VAL2FLD(RCC_PLLCFGR_PLLR, 0b00);  // R = 2
   RCC->PLLCFGR |= RCC_PLLCFGR_PLLREN;                // Enable PLLCLK output

   // Enable PLL and wait until it's locked
   RCC->CR |= RCC_CR_PLLON;
   while(_FLD2VAL(RCC_CR_PLLRDY, RCC->CR) == 0);
}

void configureClock(void){
  // Configure and turn on PLL
  configurePLL();

  // Select PLL as clock source
  RCC->CFGR = RCC_CFGR_SW_PLL | (RCC->CFGR & ~RCC_CFGR_SW);
  while((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL);

  SystemCoreClockUpdate();
}
