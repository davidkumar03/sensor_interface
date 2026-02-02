#include "stm32f405xx.h"
#include <stdint.h>
#include "math.h"

volatile uint16_t adc_raw = 0;
volatile uint8_t adc_done = 0;
double temperatureC = 0;

#define ADC_MAX_12BIT 4095.0
#define R_FIXED       10000.0

#define SH_A 0.001129148
#define SH_B 0.000234125
#define SH_C 0.0000000876741

void ADC_interrupt_init(void);


static void ADC1_GPIO_Init(void)
{
    RCC->AHB1ENR |= (1<<0);

    /* PA1 = analog */
    GPIOA->MODER |= (3U << (1 * 2));
}


static void ADC1_Init(void)
{
    /* Enable clocks */
    RCC->APB2ENR |= (1<<8);

    /* ADC prescaler = PCLK2 / 2 */
    ADC->CCR &= ~(3<<16);

    /* 12-bit resolution */
    ADC1->CR1 &= ~(3<<24);

    /* Right alignment */
    ADC1->CR2 &= ~(1<<11);

    /* Single conversion */
    ADC1->CR2 &= ~(1<<1);

    /* Sample time: 3 cycles for channel 1 */
    ADC1->SMPR2 &= ~(7U << 3);

    /* Sequence length = 1 */
    ADC1->SQR1 &= ~(0XF<<20);

    /* First conversion channel = 1 */
    ADC1->SQR3 = 1;

    /* Enable ADC */
    ADC1->CR2 |= (1<<0);

    ADC_interrupt_init();

}

void ADC_interrupt_init(void)
{
    ADC1->CR1 |= (1<<5); //EOCIE Interrupt Enable

    // Enable NVIC manually
    volatile uint32_t *ISER = (volatile uint32_t *)0xE000E100;
    uint8_t reg_index = ADC_IRQn / 32;
    uint8_t bit_pos   = ADC_IRQn % 32;
    ISER[reg_index] = (1U << bit_pos);
}

static inline void ADC1_Start(void)
{
    ADC1->CR2 |= (1<<30);
}

void ADC_IRQHandler(void)
{
    if (ADC1->SR & (1<<1))
    {
        adc_raw = ADC1->DR;   // Reading DR clears EOC
        adc_done = 1;
    }
}

double Thermistor_GetTempC(uint32_t raw_adc)
{
    if (raw_adc == 0 || raw_adc >= 4095)
        return NAN;

    double r_therm = R_FIXED * ((ADC_MAX_12BIT / raw_adc) - 1.0);
    double ln_r = log(r_therm);

    double inv_T = SH_A + SH_B * ln_r
                 + SH_C * ln_r * ln_r * ln_r;

    return (1.0 / inv_T) - 273.15;
}

int main(void)
{
    ADC1_GPIO_Init();
    ADC1_Init();

    while (1)
    {
        ADC1_Start();              // Trigger conversion

        while (!adc_done);         // Wait for ISR
        adc_done = 0;

        temperatureC = Thermistor_GetTempC(adc_raw);

        for (volatile uint32_t i = 0; i < 1000000; i++);
    }
}

