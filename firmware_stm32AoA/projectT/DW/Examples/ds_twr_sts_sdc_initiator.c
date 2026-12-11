/* MUDANCA 1 */

#include <stdint.h>

#ifndef _WINT_T
#define _WINT_T
typedef uint32_t wint_t;
#endif
#include <stdio.h>
#include <string.h>

#include <deca_device_api.h>
#include <deca_regs.h>
#include <shared_defines.h>
#include <shared_functions.h>
//#include <example_selection.h>
#include "uwb.h"
#include "i2c.h"
#include "usart.h"
#include "OLED_I2C.h"

#define TEST_DS_TWR_STS_SDC_INITIATOR
#if defined(TEST_DS_TWR_STS_SDC_INITIATOR)

/* Example application name and version to display on LCD screen. */
#define APP_NAME "久凌(电子)科技有限公司标签 v1.0"

/* Inter-ranging delay period, in milliseconds. */
#define RNG_DELAY_MS

/* Default communication configuration. We use STS with SDC DW mode. */
static dwt_config_t config = {
    5,               /* 信道号. Channel number. */
    DWT_PLEN_64,     /* Preamble length. Used in TX only. */
    DWT_PAC8,        /* Preamble acquisition chunk size. Used in RX only. */
    9,               /* Tx前导码. TX preamble code. Used in TX only. */
    9,               /* Rx前导码. RX preamble code. Used in RX only. */
    1,               /* 帧分隔符模式. 0 to use standard 8 symbol SFD, 1 to use non-standard 8 symbol, 2 for non-standard 16 symbol SFD and 3 for 4z 8 symbol SDF type */
    DWT_BR_6M8,      /* 数据速率. Data rate. */
    DWT_PHRMODE_STD, /* 物理层头模式. PHY header mode. */
    DWT_PHRRATE_STD, /* 物理层头速率. PHY header rate. */
    (65 + 8 - 8),    /* 帧分隔符超时. SFD timeout (preamble length + 1 + SFD length - PAC size). Used in RX only. */
    DWT_STS_MODE_1 | DWT_STS_MODE_SDC, /* STS模式. STS mode 1 with SDC see NOTE on SDC below*/
    DWT_STS_LEN_64,  /* STS长度. STS length see allowed values in Enum dwt_sts_lengths_e */
    DWT_PDOA_M0      /* PDOA mode off */
};

/* Default antenna delay values for 64 MHz PRF. See NOTE 1 below. */
#define TX_ANT_DLY 16385
#define RX_ANT_DLY 16385

/* Frames used in the ranging process (4-byte unique chip MAC ID). */
static uint8_t tx_poll_msg[]  = {0x41, 0x88, 0, 0xCA, 0xDE, 'P', 'D', 'o', 'A', 0x21, 0, 0, 0, 0};
static uint8_t rx_resp_msg[]  = {0x41, 0x88, 0, 0xCA, 0xDE, 'o', 'A', 'P', 'D', 0x10, 0x02, 0, 0, 0, 0};
static uint8_t tx_final_msg[] = {0x41, 0x88, 0, 0xCA, 0xDE, 'P', 'D', 'o', 'A', 0x23, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

/* Length of the common part of the message (up to and including the function code). */
#define ALL_MSG_COMMON_LEN        10

/* Indexes to access fields in the frames defined above. */
#define ALL_MSG_SN_IDX            2
#define POLL_MSG_TAGMAC_SN_IDX    10
#define RESP_MSG_TAGMAC_SN_IDX    11
#define RESP_MSG_DIST_IDX         15
#define RESP_MSG_ANGLE_IDX        19
#define FINAL_MSG_POLL_TX_TS_IDX  10
#define FINAL_MSG_RESP_RX_TS_IDX  14
#define FINAL_MSG_FINAL_TX_TS_IDX 18

/* Frame sequence number, incremented after each transmission. */
static uint8_t frame_seq_nb = 0;

/* Buffer to store received response message. */
#define RX_BUF_LEN 40
static uint8_t rx_buffer[RX_BUF_LEN];

/* Hold copy of status register state here for reference. */
static uint32_t status_reg = 0;

/* Delay between frames, in UWB microseconds. */
#define POLL_TX_TO_RESP_RX_DLY_UUS 690
#define RESP_RX_TO_FINAL_TX_DLY_UUS 880
#define RESP_RX_TIMEOUT_UUS 300
#define PRE_TIMEOUT 5

/* Time-stamps of frames transmission/reception, expressed in device time units. */
static uint64_t poll_tx_ts;
static uint64_t resp_rx_ts;
static uint64_t final_tx_ts;

extern dwt_txconfig_t txconfig_options;

/* Last 8 hex digits (32-bit unique chip Part ID) of the DW3000 MAC */
static uint32_t tagMac = 0;

static float distance;
static float angle;

void display_to_lcd_twr(result_t Res)
{
    static int display_idx = 0;

    if (++display_idx % 5 == 0)
    {
        char buf_dist[64];
        memset(buf_dist, 0, sizeof(buf_dist));
        sprintf(buf_dist, " D : %3.2f m   ", Res.dist_cm / 100.0);
        OLED_ShowStr(4, 4, (unsigned char *)buf_dist);

        char buf_deg[64];
        memset(buf_deg, 0, sizeof(buf_deg));
        sprintf(buf_deg, " A : %3.1f   ", Res.angle);
        OLED_ShowStr(4, 6, (unsigned char *)buf_deg);
    }
}

static void display_tag_mac_oled(uint32_t mac)
{
    char buf_mac[24];
    snprintf(buf_mac, sizeof(buf_mac), "MAC: %08lX", (unsigned long)mac);
    OLED_ShowStrCentered(6, buf_mac);
}

static void ranging_process(void)
{
    /* Clear all events */
    dwt_write32bitreg(SYS_STATUS_ID, 0xFFFFFFFF);

    /* Write Poll frame with 4-byte unique tagMac and trigger TX */
    tx_poll_msg[ALL_MSG_SN_IDX] = frame_seq_nb;
    memcpy(&tx_poll_msg[POLL_MSG_TAGMAC_SN_IDX], &tagMac, sizeof(tagMac));
    dwt_writetxdata(sizeof(tx_poll_msg), tx_poll_msg, 0);
    dwt_writetxfctrl(sizeof(tx_poll_msg) + FCS_LEN, 0, 1);
    dwt_starttx(DWT_START_TX_IMMEDIATE | DWT_RESPONSE_EXPECTED);

    /* Poll for reception of a frame or error/timeout */
    while (!((status_reg = dwt_read32bitreg(SYS_STATUS_ID)) & (SYS_STATUS_RXFCG_BIT_MASK | SYS_STATUS_ALL_RX_TO | SYS_STATUS_ALL_RX_ERR)))
    { };

    frame_seq_nb++;
    if (status_reg & SYS_STATUS_RXFCG_BIT_MASK)
    {
        uint32_t frame_len;
        int16_t stsqual;

        /* Clear good RX frame event and TX frame sent in the DW3000 status register */
        dwt_write32bitreg(SYS_STATUS_ID, SYS_STATUS_RXFCG_BIT_MASK | SYS_STATUS_TXFRS_BIT_MASK);

        if (dwt_readstsquality(&stsqual))
        {
            frame_len = dwt_read32bitreg(RX_FINFO_ID) & RXFLEN_MASK;
            if (frame_len <= RX_BUF_LEN)
            {
                dwt_readrxdata(rx_buffer, frame_len, 0);
            }

            rx_buffer[ALL_MSG_SN_IDX] = 0;
            if (memcmp(rx_buffer, rx_resp_msg, ALL_MSG_COMMON_LEN) == 0 &&
                memcmp(&rx_buffer[RESP_MSG_TAGMAC_SN_IDX], &tagMac, sizeof(tagMac)) == 0)
            {
                uint32_t final_tx_time;
                int ret;

                /* Retrieve poll transmission and response reception timestamps */
                poll_tx_ts = get_tx_timestamp_u64();
                resp_rx_ts = get_rx_timestamp_u64();

                /* Compute final message transmission time */
                final_tx_time = (resp_rx_ts + (RESP_RX_TO_FINAL_TX_DLY_UUS * UUS_TO_DWT_TIME)) >> 8;
                dwt_setdelayedtrxtime(final_tx_time);

                /* Final TX timestamp is the programmed time plus TX antenna delay */
                final_tx_ts = (((uint64_t)(final_tx_time & 0xFFFFFFFEUL)) << 8) + TX_ANT_DLY;

                /* Write timestamps into the Final message */
                final_msg_set_ts(&tx_final_msg[FINAL_MSG_POLL_TX_TS_IDX], poll_tx_ts);
                final_msg_set_ts(&tx_final_msg[FINAL_MSG_RESP_RX_TS_IDX], resp_rx_ts);
                final_msg_set_ts(&tx_final_msg[FINAL_MSG_FINAL_TX_TS_IDX], final_tx_ts);

                /* Write and send Final message */
                tx_final_msg[ALL_MSG_SN_IDX] = frame_seq_nb;
                dwt_writetxdata(sizeof(tx_final_msg), tx_final_msg, 0);
                dwt_writetxfctrl(sizeof(tx_final_msg) + FCS_LEN, 0, 1);
                ret = dwt_starttx(DWT_START_TX_DELAYED);

                if (ret == DWT_SUCCESS)
                {
                    while (!(dwt_read32bitreg(SYS_STATUS_ID) & SYS_STATUS_TXFRS_BIT_MASK))
                    { };

                    dwt_write32bitreg(SYS_STATUS_ID, SYS_STATUS_TXFRS_BIT_MASK);
                    frame_seq_nb++;

                    memcpy(&distance, &rx_buffer[RESP_MSG_DIST_IDX], 4);
                    memcpy(&angle, &rx_buffer[RESP_MSG_ANGLE_IDX], 4);

                    {
                        result_t Res;
                        Res.angle = angle;
                        Res.dist_cm = distance * 100.0f;
//                      display_to_lcd_twr(Res);
                    }
                }
            }
        }
    }
    else
    {
        /* Clear RX error/timeout events in the DW3000 status register */
        dwt_write32bitreg(SYS_STATUS_ID, SYS_STATUS_ALL_RX_TO | SYS_STATUS_ALL_RX_ERR);
    }
}

int ds_twr_sts_sdc_initiator(void)
{
    /* Clear any startup text ("Hello" / "PDoA") and show centered splash for 2.5s */
    OLED_CLS();
    OLED_ShowStrCentered(2, "26K59 UWB Swarm");
    OLED_ShowStrCentered(4, "System.");
    HAL_Delay(2500);
    OLED_CLS();

    /* Display application name on serial */
    _dbg_printf((unsigned char *)APP_NAME);

    /* Configure SPI rate, DW3000 supports up to 38 MHz */
    port_set_dw_ic_spi_fastrate();

    /* Reset DW IC */
    reset_DWIC();

    Sleep(2);

    while (!dwt_checkidlerc())
    { };

    if (dwt_initialise(DWT_DW_INIT) == DWT_ERROR)
    {
        _dbg_printf((unsigned char *)"INIT FAILED     ");
        while (1)
        { };
    }

    if (dwt_configure(&config))
    {
        _dbg_printf((unsigned char *)"CONFIG FAILED     ");
        while (1)
        { };
    }

    dwt_configuretxrf(&txconfig_options);

    dwt_setrxantennadelay(RX_ANT_DLY);
    dwt_settxantennadelay(TX_ANT_DLY);

    dwt_setrxaftertxdelay(POLL_TX_TO_RESP_RX_DLY_UUS);
    dwt_setrxtimeout(RESP_RX_TIMEOUT_UUS);
    dwt_setpreambledetecttimeout(PRE_TIMEOUT);

    dwt_setleds(DWT_LEDS_ENABLE | DWT_LEDS_INIT_BLINK);

#ifdef HW_PA
    dwt_setlnapamode(DWT_LNA_ENABLE | DWT_PA_ENABLE);
    dwt_setfinegraintxseq(0);
#endif

    /* Read last 8 hex digits (32-bit unique chip Part ID), valid after dwt_initialise() */
    tagMac = dwt_getpartid();

    /* Show "AoA Tag" at the top (row 1) and centered MAC address at the bottom (row 6) */
    OLED_ShowStrCentered(1, "AoA Tag");
    display_tag_mac_oled(tagMac);
    _dbg_printf("标签配置成功 MAC:%08lX\n", (unsigned long)tagMac);

    /* Loop forever initiating ranging exchanges */
    while (1)
    {
        ranging_process();

        uint32_t slot_offset_ms = (tagMac & 0x0FU) * 40U;
        uint32_t jitter_ms      = ((tagMac ^ frame_seq_nb) & 0x07U);
        int delay_time          = (int)(60U + slot_offset_ms + jitter_ms);

        Sleep(delay_time);
    }
}
#endif
