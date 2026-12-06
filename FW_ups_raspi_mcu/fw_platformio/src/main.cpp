/*
*This is firmware for an ATtiny (AVR-0/1 series) microcontroller acting as a UPS controller for a Raspberry Pi. It watches a supercapacitor and a power-fail signal, and when mains power is lost it tells the Pi to shut down gracefully, then cuts the Pi's power once the Pi says it's done.
*
*Hardware overview
*Pin	Direction	Purpose
*PA2	Input	    /CAPGOOD from an LTC4041 (supercap charger). Low = supercap fully charged
*PA4	Input	    Power-fail indicator. High = power failed
*PC1	Input	    From Pi GPIO21. High = Pi finished shutting down
*PC2	Output	    To Pi GPIO16. High = request shutdown
*PB1	Output	    Controls the power switch feeding the Pi. High = Pi powered
*PB0	Output	    Status LED
*
*/

#define F_CPU 20000000UL

#include <avr/io.h>
#include <util/delay.h>
#include <avr/interrupt.h>


/* !!!!!!!!! The ADC logic is currently untested and unused !!!!!! */

//Adc in is 1:3 with SCAP
//SCAP target is 3.3V, ADC in target is 1V
//ADC result is RES = (1023*VIN) / Vref
//if VIN = 1V, VREF = 5V, RES is around 200, threshold should be below this
#define THRESHOLD 190

static void clock_init(void)
{
    // Unlock protected registers
    CCP = CCP_IOREG_gc;

    // Disable the main clock prescaler
    CLKCTRL.MCLKCTRLB = 0;
}

static void ADC0_init(void)
{
    // Select analog input (example: AIN1 = PA1)
    ADC0.MUXPOS = ADC_MUXPOS_AIN6_gc;

    // VDD reference, prescaler /16
    ADC0.CTRLC = ADC_REFSEL_VDDREF_gc | ADC_PRESC_DIV16_gc;

    // Enable ADC
    ADC0.CTRLA = ADC_ENABLE_bm;
}

static uint16_t ADC0_read(void)
{
    ADC0.COMMAND = ADC_STCONV_bm;

    while (!(ADC0.INTFLAGS & ADC_RESRDY_bm))
        ;

    ADC0.INTFLAGS = ADC_RESRDY_bm;

    return ADC0.RES;
}

volatile uint32_t ticks = 0;
static void systick_init(void)
{
    // 20 MHz / 2 = 10 MHz
    TCB0.CTRLA = TCB_CLKSEL_CLKDIV2_gc;

    // Period = 10000 counts = 1 ms
    TCB0.CCMP = 10000 - 1;

    // Periodic interrupt mode
    TCB0.CTRLB = TCB_CNTMODE_INT_gc;

    // Enable interrupt
    TCB0.INTCTRL = TCB_CAPT_bm;

    // Enable timer
    TCB0.CTRLA |= TCB_ENABLE_bm;

    sei();
}

ISR(TCB0_INT_vect)
{
    ticks++;

    // Clear interrupt flag
    TCB0.INTFLAGS = TCB_CAPT_bm;
}

/*
PA2: /CAPGOOD, when low, supercap is fully charged to target level
PA4: power fail input, when high, power fail was triggered
PC1: connected to Raspberry Pi GPIO21, when High shitdown sequence is complete
PC2: connected to Raspberry Pi GPIO16, when High shutdown is requested
PB1: connected to power switch that gives power to Raspberry Pi. When High power is enabled
PB0: signaling LED
*/
static void gpio_init(void)
{   
    //Setup Inputs

    // Configure as inputs
    PORTC.DIRCLR = PIN1_bm | PIN3_bm;
    PORTA.DIRCLR = PIN2_bm | PIN4_bm;
    // Disable pull-ups (high impedance)
    PORTC.PIN1CTRL = 0;
    PORTC.PIN3CTRL = 0;
    PORTA.PIN2CTRL = 0;
    PORTA.PIN4CTRL = 0;

    //setup Ouutputs
    PORTB.DIRSET = PIN0_bm; //PB0 out
    PORTB.DIRSET = PIN1_bm; //PB1 out
    PORTC.DIRSET = PIN2_bm; //PC2 out
}
/*
ATtiny                              Raspberry Pi
------                              ------------
GPIO -> GPIO16 high ----------->    Request shutdown

                                    Linux shuts down...

GPIO21 high <-------------          GPIO goes HIGH

ATtiny GPIO removes power
*/
typedef enum state_t {
    UPS_START,
    UPS_CHARGING,
    UPS_READY,
    UPS_CHECKINPOWERFAIL,
    REQUEST_SHUTDOWN_PI,
    WAIT_SHUTDOWNCOMPLETE_PI,
    POWER_OFF
} state_t;

static state_t state = UPS_START;

int main(void)
{
    clock_init();
    gpio_init(); //configure the connected gpios (temporarily unused) as input

    while (1)
    {
        switch(state){
            case UPS_START:
            {
                //put all outputs in start mode
                PORTB.OUTCLR = PIN1_bm;     //set PB1 Low (Start Pin)
                PORTC.OUTCLR = PIN2_bm;
                PORTB.OUTCLR = PIN0_bm;
                _delay_ms(2000);
                //Blink just to signal that the UPS is starting
                for(int i=0; i<10; i++){
                    PORTB.OUTTGL = PIN0_bm;
                    _delay_ms(100);
                }
                state = UPS_CHARGING;
            }
            break;
            case UPS_CHARGING:
            {
                PORTB.OUTTGL = PIN0_bm;         //Blink slow while charging
                _delay_ms(300);
                
                if (!(PORTA.IN & PIN2_bm)){    //read PA2, if LOW proceed to next state (LTC4041 CAPGD high, /CAP_PGOOD active Low)
                    state = UPS_READY;
                    PORTB.OUTCLR = PIN0_bm;             //leave PB0 (LED) off
                }
            }
            break;
            case UPS_READY:
            {
                //Blink fast before enabling turn on switch
                for(int i=0; i<10; i++){
                    PORTB.OUTTGL = PIN0_bm;
                    _delay_ms(50);
                }
                PORTB.OUTSET = PIN0_bm;             //leave PB0 (LED) active
                PORTB.OUTSET = PIN1_bm;             //enable PB1 High (Start Pin)
                state = UPS_CHECKINPOWERFAIL;
            }
            break;
            case UPS_CHECKINPOWERFAIL:
            {                                       //Check PA4 to go High (LTC4041 /PFO active Low, PWFAIL active high)
                if((PORTA.IN & PIN4_bm)){          //double check PA4 and go to shutdown sequence if PFI is received
                    _delay_ms(10);                  //wait 10 ms to assess if the power failure persists
                    if ((PORTA.IN & PIN4_bm))         //if failure persists, proceed to shutdown
                    {
                      state = REQUEST_SHUTDOWN_PI; 
                    }
                }
            }
            break;
            case REQUEST_SHUTDOWN_PI:
            {
                PORTC.OUTSET = PIN2_bm;             //set High PC2 (shutdown signal)
                _delay_ms(400);                     //wait 400 ms
                PORTC.OUTCLR = PIN2_bm;             //set Low PC2 (shutdown signal)

                //Blink fast
                for(int i=0; i<30; i++){
                    PORTB.OUTTGL = PIN0_bm;
                    _delay_ms(50);
                }

                PORTB.OUTCLR = PIN0_bm;             //leave PB0 (LED) off
                state = WAIT_SHUTDOWNCOMPLETE_PI;
            }
            break;
            case WAIT_SHUTDOWNCOMPLETE_PI:
            {
                if(PORTC.IN & PIN1_bm){             //Check PC1 to go High
                    state = POWER_OFF;
                }
            }
            break;
            case POWER_OFF:
            {
                //Blink fast before enabling turn off switch
                for(int i=0; i<20; i++){
                    PORTB.OUTTGL = PIN0_bm;
                    _delay_ms(50);
                }
                PORTB.OUTCLR = PIN0_bm;             //disable PB0 (LED)
                PORTB.OUTCLR = PIN1_bm;             //reset PB1 to Low (5V out disconnected)
                _delay_ms(1000);
                state = UPS_START;
            }
            break;

            default:
                state = UPS_START;
            break;
        }   
    }
}
