#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/gpio.h"
#include "hardware/dma.h"

/* 7-segment display message buffer, msg[8]

 Note how we've added in the positions as well to make it 
 more SPI-and-DMA-friendly.  So when we configure DMA, we 
 can just copy this buffer to SPI directly and not make 
 any new modifications.

 DMA messes up when we don't align the buffer to 16 bytes,
 so we use the `__attribute__((aligned(16)))` to ensure
 that the buffer is aligned correctly when DMA accesses it.

 We also removed the `static` keyword since the autotest 
 needs to be able to get the address of this array.  
 (Think about why we might need that...)
 `static` variables are not accessible outside the file 
 they are defined in.

 When we update the characters, we will only update [7:0] bits.
*/
uint16_t __attribute__((aligned(16))) msg[8] = {
    (0 << 8) | 0x3F, // seven-segment value of 0
    (1 << 8) | 0x06, // seven-segment value of 1
    (2 << 8) | 0x5B, // seven-segment value of 2
    (3 << 8) | 0x4F, // seven-segment value of 3
    (4 << 8) | 0x66, // seven-segment value of 4
    (5 << 8) | 0x6D, // seven-segment value of 5
    (6 << 8) | 0x7D, // seven-segment value of 6
    (7 << 8) | 0x07, // seven-segment value of 7
};

extern char font[]; // Font mapping for 7-segment display
extern const int SPI_7SEG_SCK; extern const int SPI_7SEG_CSn; extern const int SPI_7SEG_TX;
static int index = 0; // Current index in the message buffer
extern int SEG7_DMA_CHANNEL;

void display_init_bitbang() {
    // fill in  14,13,15
    //SCK
    gpio_set_function(14, GPIO_FUNC_SIO);
    gpio_set_dir(14, GPIO_OUT);
    gpio_put(14, 0);

    //CSN
    gpio_set_function(13, GPIO_FUNC_SIO);
    gpio_set_dir(13, GPIO_OUT);
    gpio_put(13, 1);

    //TX
    gpio_set_function(15, GPIO_FUNC_SIO);
    gpio_set_dir(15, GPIO_OUT);
    gpio_put(15, 0);

}

void display_bitbang_spi() {
    // fill in   
    
    for(int i = 0; i < 8; i++)
    {
        //set CSN active low
        gpio_put(13,0);
        sleep_us(10);

        uint16_t message = msg[i] & 0b11111111111;

        for(int bit = 15; bit >= 0; bit--)
        {
            //SET TX BIT MESSAGE
            gpio_put(15, (message >> bit) & 0b01);
            sleep_us(1);
            
            //set SCK
            gpio_put(14,1);
            sleep_us(5);
            gpio_put(14,0);
            sleep_us(5);
        }
        
        //set CSN back to high
        gpio_put(13,1);
        sleep_us(10);
    }
}

void display_init_spi() {
    // fill in  
    gpio_set_function(14, GPIO_FUNC_SPI);
    gpio_set_function(13, GPIO_FUNC_SPI);
    gpio_set_function(15, GPIO_FUNC_SPI);

    spi_init(spi1, 125000); //clk rate
    spi_set_format(spi1, 16, 0, 0, SPI_MSB_FIRST); //set spi format of 16 size.

}

void display_print() {
    // fill in    
    for(int i = 0; i < 8; i++)
    {
        uint16_t message = msg[i] & 0b11111111111;

        spi_write16_blocking(spi1, &message, 1);
    }
}

void display_init_dma() {
    // fill in  
    dma_channel_set_read_addr(SEG7_DMA_CHANNEL, msg, false);
    dma_channel_set_write_addr(SEG7_DMA_CHANNEL, &spi_get_hw(spi1)->dr, false); //set destination address
    dma_channel_set_trans_count(SEG7_DMA_CHANNEL, dma_encode_endless_transfer_count(), false); //set transfer count with self trigger

    dma_channel_config_t config = dma_channel_get_default_config(SEG7_DMA_CHANNEL);

    channel_config_set_transfer_data_size(&config, DMA_SIZE_16);
    channel_config_set_read_increment(&config, true); //set read to increment each 2 bytes
    channel_config_set_write_increment(&config, false);
    channel_config_set_ring(&config, false, 4); // set wrap to 4 for read address
    channel_config_set_dreq(&config, spi_get_dreq(spi1, true)); //set dreq
    channel_config_set_enable(&config, true); //enable

    uint32_t control = config.ctrl;
    dma_hw->ch[SEG7_DMA_CHANNEL].ctrl_trig = control; //from dma_get_channel_config();

    //X = 4    2^4
}

/***************************************************************** */

// We provide you with this function for directly displaying characters.
// This accounts for the decimal point in the 7-segment display, as well as
// the SPI/DMA-friendly format of the message buffer.
void display_char_print(const char message[]) {
    int dp_found = 0; 
    int out_idx = 0;
    for (int i = 0; i < 8 && message[i] != '\0'; i++) {
        if (message[i] == '.') {
            if (dp_found) {
                continue; // Ignore additional decimal points
            }
            if (out_idx > 0) {
                msg[out_idx - 1] |= (1 << 7); // Set decimal point bit
            }
            dp_found = 1;
        } else {
            uint16_t seg = font[(unsigned char)message[i]];
            // Insert position bits at bits 8-10
            seg |= (out_idx & 0x7) << 8;
            msg[out_idx] = seg;
            out_idx++;
        }
    }
    // Clear remaining digits if message shorter than 8
    for (; out_idx < 8; out_idx++) {
        msg[out_idx] = (out_idx << 8); // Only position bits, blank char
    }
}
