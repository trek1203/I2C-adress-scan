#include "stm32f4xx.h"
#define led_on (GPIOC->BSRR |= GPIO_BSRR_BR13);
#define led_off (GPIOC->BSRR |= GPIO_BSRR_BS13);
#define i2c_start (I2C1->CR1 |= I2C_CR1_START);
#define i2c_stop (I2C1->CR1 |= I2C_CR1_STOP);
volatile uint8_t data = 0;
uint8_t capacity = 5;
uint8_t size = 0;
int* Adresses = new int[capacity];
//--- PINS ---//
//  PB6 - I2C SCL
//  PB7 - I2C SDA
//  PA9 - USART TXD
//  PA10 - USART RXD
//  PC13 - LED 


void delay_ms(volatile uint32_t ms){
    for(volatile uint32_t i = 0; i < ms * 2000; i++);
}


uint8_t USART_read(){
    while(!(USART1->SR & USART_SR_RXNE));
    return USART1->DR;
}


inline void USART_send(uint8_t data){
    while(!(USART1->SR & USART_SR_TXE));
    USART1->DR = data;
}


void USART_send_string(const char* str){
    while(*str){
        USART_send(*str++);
    }
}

void USART_send_adress(uint8_t address){
    char buffer[5]; // "0xXX "
    buffer[0] = '0';
    buffer[1] = 'x';
    uint8_t high = (address >> 4) & 0x0F;
    buffer[2] = (high < 10) ? ('0' + high) : ('A' + high - 10); //High nibble
    uint8_t low = address & 0x0F;
    buffer[3] = (low < 10) ? ('0' + low) : ('A' + low - 10); //Low nibble
    buffer[4] = ' '; //Space
    buffer[5] = '\0'; //End of line
    USART_send_string(buffer);
}


void extension_dinamic_array(){
    capacity *= 2;
    int* NewArr = new int[capacity];
    for(uint8_t i = 0; i < size; i++){
        NewArr[i] = Adresses[i];
    }    
    delete[] Adresses; 
    Adresses = NewArr;
}


void i2c_scan(){
    for(uint8_t i = 8; i < 120; i++){
        i2c_start
        while(!(I2C1->SR1 & I2C_SR1_SB)); //Waiting for START to be generaned
        I2C1->DR = i << 1;
        uint32_t timeout = 10000;
        while(!(I2C1->SR1 & (I2C_SR1_ADDR | I2C_SR1_AF))){
            timeout--;
            if(timeout == 0) break;
        }
        if(I2C1->SR1 & I2C_SR1_ADDR){ //Adress found
            volatile uint32_t temp = I2C1->SR2;
            (void)temp;
            i2c_stop 
            while(I2C1->CR1 & I2C_CR1_STOP);
            if(size < capacity){
                Adresses[size++] = i;
            }    
            else{
                extension_dinamic_array();
                Adresses[size++] = i;
                }
        }
        else if(I2C1->SR1 & I2C_SR1_AF){ //No ACK. Adress not found
            I2C1->SR1 &=~ I2C_SR1_AF;
            i2c_stop
            while(I2C1->CR1 & I2C_CR1_STOP);
        }
        else {
            i2c_stop
            while(I2C1->CR1 & I2C_CR1_STOP);
            I2C1->CR1 |= I2C_CR1_PE;
        }
        delay_ms(1);

    }
    
}


int main(){
    delay_ms(100);
    //--- INIT RCC---//
    RCC->CR |= RCC_CR_HSEON; //External clocking 25MHz
    while(!(RCC->CR & RCC_CR_HSERDY)); //waiting for readiness
    RCC->CFGR |= (0b01U << RCC_CFGR_SW_Pos); //HSE enable
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN; //Enable clocking for PORTA
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN; //Enable clocking for PORTB
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN; //Enable clocking for PORTC
    //--- PINS ---//
    //I2C
    GPIOB->MODER |= (0b10U << GPIO_MODER_MODER6_Pos); //Alternate function
    GPIOB->MODER |= (0b10U << GPIO_MODER_MODER7_Pos);
    GPIOB->OTYPER |= GPIO_OTYPER_OT6 | GPIO_OTYPER_OT7; //Open drain
    GPIOB->OSPEEDR |= GPIO_OSPEEDR_OSPEED6; //High speed
    GPIOB->OSPEEDR |= GPIO_OSPEEDR_OSPEED7; 
    GPIOB->AFR[0] |= (0b0100U << GPIO_AFRL_AFSEL6_Pos); //AFR04
    GPIOB->AFR[0] |= (0b0100U << GPIO_AFRL_AFSEL7_Pos);
    //USART
    GPIOA->MODER |= (0b10U << GPIO_MODER_MODER9_Pos); //Alternate function
    GPIOA->MODER |= (0b10U << GPIO_MODER_MODER10_Pos);
    GPIOA->OSPEEDR |= ((0b11U << GPIO_OSPEEDR_OSPEED9_Pos) | (0b11 << GPIO_OSPEEDR_OSPEED10_Pos)); //High Speed
    GPIOA->AFR[1] |= ((0b0111U << GPIO_AFRH_AFSEL9_Pos) | (0b0111U << GPIO_AFRH_AFSEL10_Pos)); //AFR07
    //LED
    GPIOC->MODER |= (0b01U << GPIO_MODER_MODE13_Pos); //Output
    GPIOC->OTYPER |= GPIO_OTYPER_OT13; //Open drain
    led_off
    //--- INIT I2C---//
    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN; //Enable clocking I2C
    I2C1->CR1 &=~ I2C_CR1_PE; //I2C Disable
    I2C1->CR2 |= (25U << I2C_CR2_FREQ_Pos); //25MHz
    I2C1->CCR |= (125U << I2C_CCR_CCR_Pos); //100kHz
    I2C1->TRISE = 26; 
    I2C1->CR1 |= I2C_CR1_PE; //Enable
    //---INIT USART---//
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN; //Enable clocking of USART1
    USART1->BRR = 217;
    USART1->CR1 &= ~USART_CR1_M; //8 data bits
    USART1->CR2 &= ~USART_CR2_STOP; //1 stop-bit
    USART1->CR1 &= ~USART_CR1_PCE; //No parity
    USART1->CR1 |= (USART_CR1_TE | USART_CR1_RE); //Enable transmitter and reciever
    USART1->CR1 |= USART_CR1_UE; //USART enable 
    delay_ms(100);
    USART_send_string("Please send 1 to start scanning I2C adresses");
    while(1){
        data = USART_read();
        if (data == '1') break;
    }

    i2c_scan();
    USART_send_string("Scanning complete. Founded adresses: ");
    for(uint8_t i = 0; i < size; i++){
        USART_send_adress(Adresses[i]);
    }
   
    while(1){ //Scanning complete. Blink LED
        led_on;
        delay_ms(500);
        led_off; 
        delay_ms(500);
    }
    return 0;
}

















