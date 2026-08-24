#include "flex.h"
#include "esp_adc/adc_oneshot.h"

static adc_oneshot_unit_handle_t adc1_handle;

void flex_init(void)
{
    adc_oneshot_unit_init_cfg_t init_cfg = {
        .unit_id = ADC_UNIT_1,
    };
    adc_oneshot_new_unit(&init_cfg, &adc1_handle);

    adc_oneshot_chan_cfg_t chan_cfg = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .atten = ADC_ATTEN_DB_12,
    };
    adc_oneshot_config_channel(adc1_handle, ADC_CHANNEL_6, &chan_cfg);  // GPIO34
    adc_oneshot_config_channel(adc1_handle, ADC_CHANNEL_7, &chan_cfg);  // GPIO35
}

void flex_citaj(int *flex1, int *flex2)
{
    adc_oneshot_read(adc1_handle, ADC_CHANNEL_6, flex1);
    adc_oneshot_read(adc1_handle, ADC_CHANNEL_7, flex2);
}