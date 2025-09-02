/**
 * Hey i'm Florian Blavec :)
 *
 * Description : flanger, upper pot is time offset, bottom is lfo frequency
 */

#include "pico/stdlib.h"
#include <stdlib.h>
#include "hardware/irq.h"  // interrupts
#include "hardware/pwm.h"  // pwm 
#include "hardware/sync.h" // wait for interrupt 
#include "hardware/adc.h" // adc_*()
#include <math.h>

#define LED_PIN1 3
#define LED_PIN2 4
#define AUDIO_OUT 6
#define AUDIO_IN 26
#define PARAM1 27
#define PARAM2 28
#define MAX_BUFFER_SIZE 2000
#define MAX_LFO_CYCLE 1000000
#define PI 3.14159

//input Pin 26 value
uint16_t raw;

//input Pin 27 value
uint16_t delay_time;

//input Pin 28 value
uint16_t lfo_raw;
float lfo_time = 1;
//size of the lfo steps

float ramp_step = 0.01f;
float lfo_depth = 250.0f;
float lfo_pos = 0.0f;
float lfo_value = 0.0f;
//fixed feedback value
float feedback = 0.95f;

int buffer_size = MAX_BUFFER_SIZE;
uint16_t buffer[MAX_BUFFER_SIZE];
int headr = 0;
int headw = -1;

int delay_samples = 500; // Variable

//sin approx from a value x between 0 and 2
float fast_sin(float x){
    float xm = x-1;
    return -4*(xm*(1-fabsf(xm)));
}

void pwm_interrupt_handler() {
    //Read ADC inputs for audio and pots
    adc_select_input(0);
    raw = adc_read();
    if (headr % (buffer_size) == 0){
        adc_select_input(1);
        delay_time = adc_read();
        adc_select_input(2);
        lfo_raw = adc_read();

        //set LFO
        lfo_time = (float)((lfo_raw > 0 ? lfo_raw : 1)/65535.0f);
        ramp_step = 1/(lfo_time*MAX_LFO_CYCLE);
        //lfo update
        lfo_pos = fmod(lfo_pos+ramp_step, 2.0f);
        float lfo_sine = fast_sin(lfo_pos);
        lfo_value = lfo_depth*lfo_sine;
    }

    // Calculer le delay en samples
    delay_samples = (int)((delay_time + lfo_value) * buffer_size / 65535.0);
    
    // Limiter le delay
    if (delay_samples < 1) delay_samples = 1;
    if (delay_samples >= buffer_size) delay_samples = buffer_size - 1;
    
    // Calculer la position de lecture
    int headr = (headw - delay_samples + buffer_size) % buffer_size;
    
    // Mixer avec feedback
    uint32_t mixed = ((uint32_t)buffer[headr] * feedback + raw) / 2;
    buffer[headw] = (mixed > 65535) ? 65535 : mixed;

    pwm_set_gpio_level(LED_PIN1, (lfo_pos < ramp_step*100) ? 65535 : 0);
    pwm_set_gpio_level(LED_PIN2, buffer[headr]);

    pwm_set_gpio_level(AUDIO_OUT, (uint16_t)(buffer[headr]));
    headw = (headw + 1) % buffer_size;
    
    pwm_clear_irq(pwm_gpio_to_slice_num(LED_PIN1));//Trigger to interupt
    pwm_clear_irq(pwm_gpio_to_slice_num(LED_PIN2));
    pwm_clear_irq(pwm_gpio_to_slice_num(AUDIO_OUT));
}

int main(void) {
    adc_init();
    adc_gpio_init(AUDIO_IN);
    adc_gpio_init(PARAM1);
     adc_gpio_init(PARAM2);
    /// \tag::setup_pwm[]
    gpio_set_function(LED_PIN1, GPIO_FUNC_PWM);
    gpio_set_function(LED_PIN2, GPIO_FUNC_PWM);
    gpio_set_function(AUDIO_OUT, GPIO_FUNC_PWM);
    int led1_pin_slice = pwm_gpio_to_slice_num(LED_PIN1);
    int led2_pin_slice = pwm_gpio_to_slice_num(LED_PIN2);
    int audio_pin_slice = pwm_gpio_to_slice_num(AUDIO_OUT);

    pwm_clear_irq(led1_pin_slice);
    pwm_set_irq_enabled(led1_pin_slice, true);
    pwm_clear_irq(led2_pin_slice);
    pwm_set_irq_enabled(led2_pin_slice, true);
    pwm_clear_irq(audio_pin_slice);
    pwm_set_irq_enabled(audio_pin_slice, true);
    
    irq_set_exclusive_handler(PWM_IRQ_WRAP, pwm_interrupt_handler);
    irq_set_enabled(PWM_IRQ_WRAP, true);
    
    pwm_config config = pwm_get_default_config();
    pwm_config_set_clkdiv(&config, 4.0f);
    pwm_config_set_wrap(&config, 1250); 
    pwm_init(led1_pin_slice, &config, true);
    pwm_init(led2_pin_slice, &config, true);
    pwm_init(audio_pin_slice, &config, true);
    /// \end::setup_pwm[]
    pwm_set_gpio_level(LED_PIN1, 0);
    pwm_set_gpio_level(LED_PIN2, 0);
    pwm_set_gpio_level(AUDIO_OUT, 0);

    while(1) {
        __wfi(); // Wait for Interrupt
    }
}
