/*
 * File:   BP.c
 * Author: Yamen
 * PIC18F4620
 */

// PIC18F4620 Configuration Bits

// CONFIG1H
#pragma config OSC = XT
#pragma config FCMEN = OFF
#pragma config IESO = OFF

// CONFIG2L
#pragma config PWRT = OFF
#pragma config BOREN = ON
#pragma config BORV = 3

// CONFIG2H
#pragma config WDT = OFF
#pragma config WDTPS = 32768

// CONFIG3H
#pragma config CCP2MX = PORTC
#pragma config PBADEN = OFF
#pragma config LPT1OSC = OFF
#pragma config MCLRE = ON

// CONFIG4L
#pragma config STVREN = ON
#pragma config LVP = ON
#pragma config XINST = OFF

// CONFIG5L
#pragma config CP0 = OFF
#pragma config CP1 = OFF
#pragma config CP2 = OFF
#pragma config CP3 = OFF

// CONFIG5H
#pragma config CPB = OFF
#pragma config CPD = OFF

// CONFIG6L
#pragma config WRT0 = OFF
#pragma config WRT1 = OFF
#pragma config WRT2 = OFF
#pragma config WRT3 = OFF

// CONFIG6H
#pragma config WRTC = OFF
#pragma config WRTB = OFF
#pragma config WRTD = OFF

// CONFIG7L
#pragma config EBTR0 = OFF
#pragma config EBTR1 = OFF
#pragma config EBTR2 = OFF
#pragma config EBTR3 = OFF

// CONFIG7H
#pragma config EBTRB = OFF

#include <xc.h>

#define _XTAL_FREQ 4000000UL

#include "lcd_x8.h"
#include "my_adc.h"
#include "my_ser.h"
#include <stdio.h>

#define BUZZER LATCbits.LATC1
#define RELAY     LATCbits.LATC0
#define BTN PORTBbits.RB0
#define STARTVALUE 64536  

volatile unsigned long ms = 0UL;
static unsigned long limit_mwh  = 60UL;
static unsigned long used_mwh   = 0UL;
static unsigned long energy_acc = 0UL;
static unsigned char tripped    = 0;
unsigned long zero_sum = 512UL * 256UL;
unsigned char calib = 1;


 

void reloadTimer1(void)
{
    TMR1H = (unsigned char)((STARTVALUE >> 8) & 0x00FF);
    TMR1L = (unsigned char)(STARTVALUE & 0x00FF);        
}

void Timer1_isr(void)
{
    PIR1bits.TMR1IF = 0;     
    ms++;
    reloadTimer1();
}

void __interrupt(high_priority) highIsr(void)
{
    if (PIR1bits.TMR1IF) Timer1_isr();
}

void init_timer1(void)
{
    INTCON = 0;               
    T1CON  = 0b10000000;      
    reloadTimer1();
    RCONbits.IPEN = 0;          
    PIE1 = 0;
    PIE1bits.TMR1IE = 1;        
    PIR1 = 0;                   
    INTCONbits.GIEH = 1;      
    INTCONbits.GIEL = 1;      
    T1CONbits.TMR1ON = 1;     
}



unsigned long get_ms(void)
{
    unsigned long xms;
    INTCONbits.GIE = 0;
    xms = ms;
    INTCONbits.GIE = 1;
    return xms;
}

void initPorts(void)
{
    ADCON1 = 0b00001100;
    LATA = LATB = LATD = LATE = 0;
    LATC = 1;
    TRISA = 0b00000111;
    TRISB = 0b00000001;
    INTCON2bits.RBPU = 0;
    TRISD = TRISE = 0;
    TRISC = 0b10000000;
}

void part1_run(void)
{
        static unsigned long t2 = 0UL;
    unsigned long now_ms;
    unsigned long dt_ms;
    
    char X;
    static char Y[17];
    static unsigned char z = 0;

   
    unsigned int adc_val;
    unsigned int adc_temp;
    unsigned int met_mv;
    unsigned int temp_mv;
    char volt_temp_str[17];

    if (is_byte_available())
    {
        X = read_byte_no_lib();

        if (X == 'B')
        {
            BUZZER = !BUZZER;
            delay_ms(250);
        }
        else if (X == '$')
        {
            z = 0;
            Y[0] = '\0';

            lcd_gotoxy(1, 2);
            lcd_puts((char*)"                ");
            lcd_gotoxy(1, 2);
        }

        if (z >= 16)
        {
            z = 0;
        }
        if(X != '$'){
        Y[z++] = X;
        Y[z] = '\0';
        }
    }

    now_ms = get_ms();

    if ((now_ms - t2) >= 200UL)
    {
        dt_ms = now_ms - t2;
        t2 = now_ms;
    
        adc_val = (unsigned int)read_adc_raw_no_lib(0);

        (void)read_adc_raw_no_lib(1);
        adc_temp = (unsigned int)read_adc_raw_no_lib(1);
        met_mv = (unsigned int)(((unsigned long)adc_val * 5000UL) / 1023UL);
        temp_mv = (unsigned int)(((unsigned long)adc_temp * 5000UL) / 1023UL);
        sprintf(volt_temp_str, "V=%u.%02uV  T=%u.%uC", met_mv / 1000, (met_mv % 1000) / 10, temp_mv / 10, temp_mv % 10);

        lcd_gotoxy(1, 1);
        lcd_puts(volt_temp_str);
    }

    lcd_gotoxy(1, 2);
    lcd_puts(Y);
}



unsigned long read256(void)
{
    unsigned long sum = 0;
    unsigned int i;
    for (i = 0; i < 256; i++)
    {
        sum += (unsigned int)read_adc_raw_no_lib(2);
    }
    return sum;
}

void part2_run(void)
{
    static unsigned long t1 = 0UL;
    unsigned long now_ms;
    unsigned long dt_ms;
    unsigned long avail_mwh;
    
    unsigned long s;
    unsigned long diff;

    unsigned int diff_mv;
    unsigned int current_ma;
    unsigned char turns = 20;
    unsigned char in;
    unsigned long vdd = 5000UL;
    unsigned long vl = 5000UL;
   static unsigned char lim[4]={0};
   static char i=0;
    char upstr[17];
    char downstr[17];
    
    
    
    

         
        if(is_byte_available()){
            in = read_byte_no_lib();
            if (in >= 'a' && in <= 'z') in -= ('a'-'A');
             lim[i]=in;
             if (in == 'Z'){  send_string_no_lib("\r\nZero calibration is performed.\r\n"); calib = 1;}
             else if(in == 'R')
        {
            used_mwh   = 0UL;
            energy_acc = 0UL;
            tripped    = 0;
            RELAY      = 1;
            BUZZER     = 0;
            i=0;
            send_string_no_lib("\r\nReset complete\r\n");
            
        }else if (i==0){
                if (lim[0] == 'L') {
                  send_string_no_lib("\r\nnew limit: ");  
                    i = 1;
                  
    }
            } 
             
             if(i>0 && lim[i]>='0'&&lim[i]<='9'){
                      

                 lim[i]=lim[i]-'0';
                 i++;
          if (i == 4) {                
           unsigned long sum_lim =(lim[1]*100)+(lim[2]*10)+lim[3];
               if(sum_lim != 0){
                limit_mwh = sum_lim;
              used_mwh   = 0UL;
            energy_acc = 0UL;
            tripped    = 0;
            RELAY      = 1;
            BUZZER     = 0;
            send_string_no_lib("\r\nThe limit has been updated and reset. ");  
               }
                i = 0;
            }
             }
           
        }
       
         
      



    if (calib)
    {
        calib = 0;
        unsigned long acc = 0;
        for (short k = 0; k < 4; k++) acc += read256();
        zero_sum = acc / 4;
        t1 = get_ms();
    }

    now_ms = get_ms();

    if ((now_ms - t1) >= 200UL)
    {
        dt_ms = now_ms - t1;
        t1 = now_ms;

        s = read256();


        diff = (s > zero_sum) ? (s - zero_sum) : (zero_sum - s);
        diff_mv = (unsigned int)((diff * vdd) / 261888UL);

        current_ma = 0;
        if (diff >= 62UL)
        {
            current_ma = (unsigned int)((diff_mv * 1000UL) / (60UL * turns));
        }

        if (!tripped)
        {
            energy_acc += (unsigned long)current_ma * vl * dt_ms;
            while (energy_acc >= 3600000000UL)
            {
                energy_acc -= 3600000000UL;
                used_mwh++;
            }
        }

        if (used_mwh >= limit_mwh)
        {
            used_mwh  = limit_mwh;
            avail_mwh = 0UL;
            
            RELAY     = 0;
            calib = 1;
            
            if(tripped==0){
            for(char x=1;x<=3;x++){
                 BUZZER = 1;
                 delay_ms(250);
                 BUZZER = 0;
                 delay_ms(250); 
            }
            }
            tripped   = 1;
            
        }
        else
        {
            avail_mwh = limit_mwh - used_mwh;
            RELAY     = 1;
            BUZZER    = 0;
        }

        sprintf(upstr,   "Av:%03lumWh I:%03umA", avail_mwh,current_ma );
        sprintf(downstr, "U:%03lumWh %s",used_mwh , tripped ? "CUT" : "OK ");
        lcd_gotoxy(1, 1);
        lcd_puts(upstr);
        lcd_gotoxy(1, 2);
        lcd_puts(downstr);
    }
}

void main(void)
{
    unsigned char btn_flag = 0;

    initPorts();
    lcd_init();
    setupSerial();
    init_adc_no_lib();
    init_timer1();

    lcd_putc('\f');
    delay_ms(5);

    while (1)
    {
        CLRWDT();

        if (BTN == 0)
        {
            delay_ms(20);
            if (BTN == 0)
            {
                lcd_putc('\f');
                delay_ms(5);
                btn_flag = !btn_flag;
                calib = 1;

                while (BTN == 0) CLRWDT();
                delay_ms(20);
            }
        }

        if (btn_flag == 0) part1_run();
        else               part2_run();
    }
}