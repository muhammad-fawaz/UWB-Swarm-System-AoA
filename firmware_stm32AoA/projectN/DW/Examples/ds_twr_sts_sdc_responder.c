/* MUDANCA 1 */

#include <deca_device_api.h>

#include <deca_regs.h>

#include <shared_defines.h>

#include <shared_functions.h>

#include <example_selection.h>

#include "uwb.h"

#include <string.h>

#include <math.h>


extern UART_HandleTypeDef huart1;
extern UART_HandleTypeDef huart2;




#if defined(TEST_DS_TWR_STS_SDC_RESPONDER)



/* Example application name and version to display on LCD screen. */

#define APP_NAME "久凌(电子)科技有限公司基站 v1.0"



/* Default communication configuration. We use STS with SDC DW mode. */

static dwt_config_t config = {

5, /* 信道号. Channel number. */

DWT_PLEN_64, /* Preamble length. Used in TX only. */

DWT_PAC8, /* Preamble acquisition chunk size. Used in RX only. */

9, /* Tx前导码. TX preamble code. Used in TX only. */

9, /* Rx前导码. RX preamble code. Used in RX only. */

1, /* 帧分隔符模式. 0 to use standard 8 symbol SFD, 1 to use non-standard 8 symbol, 2 for non-standard 16 symbol SFD and 3 for 4z 8 symbol SDF type */

DWT_BR_6M8, /* 数据速率. Data rate. */

DWT_PHRMODE_STD, /* 物理层头模式. PHY header mode. */

DWT_PHRRATE_STD, /* 物理层头速率. PHY header rate. */

(65 + 8 - 8), /* 帧分隔符超时. SFD timeout (preamble length + 1 + SFD length - PAC size). Used in RX only. */

DWT_STS_MODE_1 | DWT_STS_MODE_SDC, /* STS模式. STS mode 1 with SDC see NOTE on SDC below*/

DWT_STS_LEN_64,/* STS长度. STS length see allowed values in Enum dwt_sts_lengths_e */

DWT_PDOA_M3 /* PDOA mode off */

};



/* have some delay after each range (e.g. so LDC can be updated (on ARM eval boards), needs to be slightly less than RNG_DELAY_MS in the initiator example*/

#define DELAY_MS 980



/* Default antenna delay values for 64 MHz PRF. See NOTE 1 below. */

#define TX_ANT_DLY 16385

#define RX_ANT_DLY 16385



/* Frames used in the ranging process. See NOTE 2 below. */

static uint8_t rx_blink_msg[] = {0x41, 0x88, 0, 0xCA, 0xDE, 'P', 'D', 'o', 'A', 0x19, 0,0,0,0,0,0,0,0};

static uint8_t tx_rngcfg_msg[] = {0x41, 0x88, 0, 0xCA, 0xDE, 'o', 'A', 'P', 'D', 0x20, 0,0,0,0,0,0,0,0, 0,0};

static uint8_t rx_poll_msg[] = {0x41, 0x88, 0, 0xCA, 0xDE, 'P', 'D', 'o', 'A', 0x21, 0,0,0,0};

static uint8_t tx_resp_msg[] = {0x41, 0x88, 0, 0xCA, 0xDE, 'o', 'A', 'P', 'D', 0x10, 0x02, 0,0,0,0, 1,2,3,4,5,6,7,8};

static uint8_t rx_final_msg[] = {0x41, 0x88, 0, 0xCA, 0xDE, 'P', 'D', 'o', 'A', 0x23, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

/* Length of the common part of the message (up to and including the function code, see NOTE 2 below). */

#define ALL_MSG_COMMON_LEN 10

/* Index to access some of the fields in the frames involved in the process. */

#define BLINK_MSG_TAGID_SN_IDX 10

#define RNGCFG_MSG_TAGID_SN_IDX 10

#define RNGCFG_MSG_TAGADDR_SN_IDX 18

#define POLL_MSG_TAGMAC_SN_IDX 10

#define RESP_MSG_TAGMAC_SN_IDX 11

#define ALL_MSG_SN_IDX 2

#define RESP_MSG_DIST_IDX 15

#define RESP_MSG_ANGLE_IDX 19

#define FINAL_MSG_POLL_TX_TS_IDX 10

#define FINAL_MSG_RESP_RX_TS_IDX 14

#define FINAL_MSG_FINAL_TX_TS_IDX 18

/* Frame sequence number, incremented after each transmission. */

static uint8_t frame_seq_nb = 0;



/* Buffer to store received messages.

Its size is adjusted to longest frame that this example code is supposed to handle. */
#define RX_BUF_LEN 512

static uint8_t rx_buffer[RX_BUF_LEN];



/* Hold copy of status register state here for reference so that it can be examined at a debug breakpoint. */

static uint32_t status_reg = 0;



/* Delay between frames, in UWB microseconds. See NOTE 4 below. */

/* This is the delay from Frame RX timestamp to TX reply timestamp used for calculating/setting the DW3000's delayed TX function. This includes the

frame length of approximately 180 us with above configuration. */
#define POLL_RX_TO_RESP_TX_DLY_UUS 900

/* This is the delay from the end of the frame transmission to the enable of the receiver, as programmed for the DW3000's wait for response feature. */

#define RESP_TX_TO_FINAL_RX_DLY_UUS 670

/* Receive final timeout. See NOTE 5 below. */

#define FINAL_RX_TIMEOUT_UUS 300

/* Preamble timeout, in multiple of PAC size. See NOTE 6 below. */

#define PRE_TIMEOUT 5



/* Timestamps of frames transmission/reception. */

static uint64_t poll_rx_ts;

static uint64_t resp_tx_ts;

static uint64_t final_rx_ts;



/* Hold copies of computed time of flight and distance here for reference so that it can be examined at a debug breakpoint. */

static double tof;



/* Values for the PG_DELAY and TX_POWER registers reflect the bandwidth and power of the spectrum at the current

temperature. These values can be calibrated prior to taking reference measurements. See NOTE 2 below. */
extern dwt_txconfig_t txconfig_options;



#define M_PI (3.141592654f)

#define L_M (SPEED_OF_LIGHT/6.5e9f) /* Lambda, m */

#define D_M (0.0208f) /* Distance between centers of antennas, ~~(L_M/2), m */



#define MAX_TAG_SLOTS 6



static tag_reports_t rp[MAX_TAG_SLOTS];



typedef struct {

bool active;

uint32_t tag_mac;

float dist_m;

float angle_deg;

uint32_t last_seen_ms;

} tag_live_data_t;



static tag_live_data_t g_tag_live[MAX_TAG_SLOTS] = {0};

static int get_effective_tag_slot(uint32_t tag_mac, uint32_t now_ms)

{

if (tag_mac == 0U)

{

return -1;

}



/* Reuse existing slot if this tag_mac was already seen */

for (int s = 1; s < MAX_TAG_SLOTS; s++)

{

if (g_tag_live[s].active && g_tag_live[s].tag_mac == tag_mac)

{

return s;

}

}



/* Assign first unused slot */

for (int s = 1; s < MAX_TAG_SLOTS; s++)

{

if (!g_tag_live[s].active)

{

memset(&rp[s], 0, sizeof(rp[s]));

g_tag_live[s].active = true;

g_tag_live[s].tag_mac = tag_mac;

g_tag_live[s].last_seen_ms = now_ms;

return s;

}

}



/* Reuse a stale slot (>3s inactive) if all slots were previously claimed */

for (int s = 1; s < MAX_TAG_SLOTS; s++)

{

if ((now_ms - g_tag_live[s].last_seen_ms) >= 3000U)

{

memset(&rp[s], 0, sizeof(rp[s]));

g_tag_live[s].active = true;

g_tag_live[s].tag_mac = tag_mac;

g_tag_live[s].last_seen_ms = now_ms;

return s;

}

}



return -1;

}





void display_to_lcd_twr(result_t Res)

{

static int display_idx = 0;



if (++display_idx % 5 == 0)

{

char buf_dist[64];

// 将距离转换为整数部分和小数部分（保留两位小数）

int dist_cm = (int)(Res.dist_cm + 0.5f); // 距离已经是厘米，四舍五入到整数厘米

int dist_int = dist_cm / 100; // 整数部分（米）

int dist_frac = dist_cm % 100; // 小数部分（厘米，0-99）

snprintf(buf_dist, sizeof(buf_dist), " D : %d.%02d m ", dist_int, dist_frac);

OLED_ShowStr(4, 4, buf_dist, 2);



char buf_deg[64];

// 角度处理（假设角度单位为度，保留一位小数）

int angle_int = (int)Res.angle;

int angle_frac = (int)((Res.angle - angle_int) * 10 + 0.5f); // 一位小数

if (angle_frac<0)

{

angle_frac = -angle_frac;

}

// 处理四舍五入导致的进位（例如 9.96 -> 10.0）

if (angle_frac >= 10) {

angle_int += 1;

angle_frac -= 10;

}

snprintf(buf_deg, sizeof(buf_deg), " A : %d.%01d ", -angle_int, angle_frac);

OLED_ShowStr(4, 6, buf_deg, 2);

}

}







void pdoa2XY(result_t *pRes, float zeroOffset)

{

float phase_m;/* phase in [-L/2..L/2], m */

float alfa; /* phase_m/D_M [-1..1]*/

float pM, r_m;



r_m = pRes->dist_cm / 100;



/* pdoa_raw_deg & zeroOffset are both guaranteed E [-180..180] */

/* [-180..180] [-180..180] => pM E [-360..360] */

pM = pRes->pdoa_raw_deg;

pM -= zeroOffset;



if(pM < -180.0f)

{

pM += 360.0f;

}



if(pM > 180.0f)

{

pM -= 360.0f;

}



/* pM E [-180..180] */



/* Calculate new x_cm & y_cm from PDOA and Range information */



phase_m = pM * (L_M/360.0f); /* Path difference in [-L/2..L/2], m */



/* Below is a polynomial which can be used to correct Node's antenna characteristics */

if(app.pConfig->s.phaseCorrEn)

{

float coef[] = {-14205, 419, 4.59, 0.8361, 0};

/* Calculation of polynomial using Horner's method. This is O(O) */

float x = coef[0];



for(int i = 1; i < 5 ; i++)

{

x = (x*phase_m) + coef[i];

}

phase_m = x;

}



alfa = (phase_m / D_M);



(alfa > 1.0f)?(alfa = 1.0f):((alfa < -1.0f)?(alfa = -1.0f):(alfa)); /* Ensure alfa in [-1..1] */



pRes->x_cm = (D_M/2 + alfa *(r_m - phase_m/2)) * 100.0f;

pRes->y_cm = (r_m - phase_m/2) * sqrt(1- (alfa*alfa)) * 100.0f;

}





/**

@brief r95Sort()
R95 sort used by the motion filter function above
*/
void r95Sort (double s[], int l, int r)

{

int i,j;

double x;

if(l<r)

{

i = l;

j = r;

x = s[i];

while(i<j)

{

while (i<j&&s[j]>x) j--;

if (i<j) s[i++] = s[j];

while (i<j&&s[i]<x) i++;

if (i < j) s[j--] = s[i];

}

s[i] = x;

r95Sort(s, l, i-1);

r95Sort(s, i+1, r);

}

}



/**

@brief motionFilter()
perfrom the motion-filter on the x and y inputs
*/


void motionFilter(float * x, float * y, uint16_t slot)

{

if(slot > MAX_KNOWN_TAG_LIST_SIZE)

{

return ;//错误

}



if(app.pConfig->s.motionfilter == 0)

{

return;

}



if (rp[slot].filterHisIdx >= FILTER_SIZE)

{

rp[slot].filterHisIdx = fmod(rp[slot].filterHisIdx,FILTER_SIZE);

rp[slot].motionFilterReady = true;

}



rp[slot].estXHis[rp[slot].filterHisIdx] = *x;

rp[slot].estYHis[rp[slot].filterHisIdx] = *y;





rp[slot].filterHisIdx = rp[slot].filterHisIdx + 1;



if(rp[slot].motionFilterReady)

{

double tempX[FILTER_SIZE];

memcpy(tempX, &rp[slot].estXHis[0], sizeof(tempX));



double tempY[FILTER_SIZE];

memcpy(tempY, &rp[slot].estYHis[0], sizeof(tempY));



double tempAngle[FILTER_SIZE];

memcpy(tempAngle, &rp[slot].estAngleHis[0], sizeof(tempAngle));



r95Sort(tempX,0,FILTER_SIZE-1);



*x = (tempX[FILTER_SIZE/2] + tempX[FILTER_SIZE/2-1])/2;



r95Sort(tempY,0,FILTER_SIZE-1);



*y = (tempY[FILTER_SIZE/2] + tempY[FILTER_SIZE/2-1])/2;



r95Sort(tempAngle,0,FILTER_SIZE-1);

}

}





void discovery_process(uint8_t rx_buffer[], uint32_t frame_len)

{

uint64_t addr64;

memcpy(&addr64, &rx_buffer[BLINK_MSG_TAGID_SN_IDX], sizeof(addr64));

tag_addr_slot_t *tag_addr_slot = get_tag64_from_knownTagList(addr64);

//_dbg_printf("DISC1\n");

if(tag_addr_slot)

{ //_dbg_printf("DISC2\n");

/* 计算得到RNGCFG延迟发送时间并发送 */

memcpy(&tx_rngcfg_msg[RNGCFG_MSG_TAGID_SN_IDX], tag_addr_slot->addrLong, 8);

memcpy(&tx_rngcfg_msg[RNGCFG_MSG_TAGADDR_SN_IDX], &tag_addr_slot->addrShort, 2);

uint64_t blink_rx_ts = get_rx_timestamp_u64();

uint32_t rngcfg_tx_time = (blink_rx_ts + (POLL_RX_TO_RESP_TX_DLY_UUS * UUS_TO_DWT_TIME)) >> 8;

dwt_setdelayedtrxtime(rngcfg_tx_time);

dwt_writetxdata(sizeof(tx_rngcfg_msg), tx_rngcfg_msg, 0);

dwt_writetxfctrl(sizeof(tx_rngcfg_msg)+FCS_LEN, 0, 1);

int ret = dwt_starttx(DWT_START_TX_DELAYED);

//_dbg_printf("DISC3\n");

/* If dwt_starttx() returns an error, abandon this ranging exchange and proceed to the next one. See NOTE 11 below. */

if (ret == DWT_SUCCESS)

{

while (!(dwt_read32bitreg(SYS_STATUS_ID) & SYS_STATUS_TXFRS_BIT_MASK))

{ };



/* 清除接收事件. Clear good RX frame event and TX frame sent in the DW3000 status register. */

dwt_write32bitreg(SYS_STATUS_ID, SYS_STATUS_RXFCG_BIT_MASK | SYS_STATUS_TXFRS_BIT_MASK);

Sleep(5);

}

else

{

_dbg_printf("发送失败\n");

}

}

else

{

// 上报新发现的标签

if(addTagToDList(addr64))

{

signal_to_pc_new_tag_discovered(addr64);

}

}

}



static void send_tag_data_to_esp32_uart(uint32_t tag_mac, float dist_m, float angle_deg)
{
    static char esp_dma_buf[64];

    int d_cm = (int)(dist_m * 100.0f + 0.5f);
    if (d_cm < 0) d_cm = 0;
    int d_int = d_cm / 100;
    int d_frac = d_cm % 100;

    int sign = (angle_deg < 0.0f) ? -1 : 1;
    float abs_ang = (angle_deg < 0.0f) ? -angle_deg : angle_deg;
    int a_int = (int)abs_ang;
    int a_frac = (int)((abs_ang - a_int) * 10.0f + 0.5f);
    if (a_frac >= 10)
    {
        a_int++;
        a_frac -= 10;
    }

    char tx_line[64];
    int len = snprintf(tx_line, sizeof(tx_line),
                       "TAG,ID=%08lX,DIST=%d.%02d,ANG=%s%d.%d\r\n",
                       (unsigned long)tag_mac,
                       d_int, d_frac,
                       (sign < 0) ? "-" : "", a_int, a_frac);

    if (len > 0 && len < (int)sizeof(esp_dma_buf) && huart2.gState == HAL_UART_STATE_READY)
    {
        memcpy(esp_dma_buf, tx_line, (size_t)len);
        HAL_UART_Transmit_DMA(&huart2, (uint8_t *)esp_dma_buf, (uint16_t)len);
    }
}



void ranging_process(uint8_t rx_buffer[], uint32_t frame_len)

{

uint32_t tag_mac = 0;

memcpy(&tag_mac, &rx_buffer[POLL_MSG_TAGMAC_SN_IDX], sizeof(tag_mac));

uint32_t now_ms = HAL_GetTick();

int eff_slot = get_effective_tag_slot(tag_mac, now_ms);

if (eff_slot > 0 && eff_slot < MAX_TAG_SLOTS)

{

uint32_t resp_tx_time;

int ret;



/* 获取Rx Poll时间戳. Retrieve poll reception timestamp. */

poll_rx_ts = get_rx_timestamp_u64();



/* 延迟发送Tx Resp时间戳. Set send time for response. See NOTE 9 below. */

resp_tx_time = (poll_rx_ts + (POLL_RX_TO_RESP_TX_DLY_UUS * UUS_TO_DWT_TIME)) >> 8;

dwt_setdelayedtrxtime(resp_tx_time);



/* 设置发送完成后延迟开启Rx时间RESP_TX_TO_FINAL_RX_DLY_UUS. Set expected delay and timeout for final message reception. See NOTE 4 and 5 below. */

dwt_setrxaftertxdelay(RESP_TX_TO_FINAL_RX_DLY_UUS);

/* 设置接受超时时间FINAL_RX_TIMEOUT_UUS. */

dwt_setrxtimeout(FINAL_RX_TIMEOUT_UUS);



/* 写入待发送数据到DW3000准备发送,并设置发送长度. Write and send the response message. See NOTE 10 below.*/

tx_resp_msg[ALL_MSG_SN_IDX] = frame_seq_nb;

memcpy(&tx_resp_msg[RESP_MSG_TAGMAC_SN_IDX], &tag_mac, sizeof(tag_mac));

dwt_writetxdata(sizeof(tx_resp_msg), tx_resp_msg, 0); /* Zero offset in TX buffer. */

dwt_writetxfctrl(sizeof(tx_resp_msg)+FCS_LEN, 0, 1); /* Zero offset in TX buffer, ranging. */

/* 设置前导码超时时间PRE_TIMEOUT. Set preamble timeout for expected final frame from the initiator. See NOTE 6 below. */

dwt_setpreambledetecttimeout(PRE_TIMEOUT);

ret = dwt_starttx(DWT_START_TX_DELAYED | DWT_RESPONSE_EXPECTED);



/* If dwt_starttx() returns an error, abandon this ranging exchange and proceed to the next one. See NOTE 11 below. */

if (ret == DWT_ERROR)

{

return;

}



/* 查询DW3000是否接受成功|接受超时|接受错误. Poll for reception of expected "final" frame or error/timeout. See NOTE 8 below. */

while (!((status_reg = dwt_read32bitreg(SYS_STATUS_ID)) & (SYS_STATUS_RXFCG_BIT_MASK | SYS_STATUS_ALL_RX_TO | SYS_STATUS_ALL_RX_ERR)))

{ };



/* Increment frame sequence number after transmission of the response message (modulo 256). */

frame_seq_nb++;



if (status_reg & SYS_STATUS_RXFCG_BIT_MASK)

{

int16_t stsqual;

/* 清除接收事件. Clear good RX frame event and TX frame sent in the DW3000 status register. */

dwt_write32bitreg(SYS_STATUS_ID, SYS_STATUS_RXFCG_BIT_MASK | SYS_STATUS_TXFRS_BIT_MASK);



// 检查STS质量. as STS mode is used, we only consider frames that are received with good STS quality

if(dwt_readstsquality(&stsqual)) //if STS is good this will be true >= 0

{

/* 读取DW3000接收到的数据长度. A frame has been received, read it into the local buffer. */

frame_len = dwt_read32bitreg(RX_FINFO_ID) & FRAME_LEN_MAX_EX;

if (frame_len <= RX_BUF_LEN)

{

/* 读取DW3000接收到的数据.*/

dwt_readrxdata(rx_buffer, frame_len, 0);

}



/* Check that the frame is a final message sent by "DS TWR initiator" example.

As the sequence number field of the frame is not used in this example, it is cleared to ease the validation of the frame. */
rx_buffer[ALL_MSG_SN_IDX] = 0;

if (memcmp(rx_buffer, rx_final_msg, ALL_MSG_COMMON_LEN) == 0)

{

uint32_t poll_tx_ts, resp_rx_ts, final_tx_ts;

uint32_t poll_rx_ts_32, resp_tx_ts_32, final_rx_ts_32;

double Ra, Rb, Da, Db;

int64_t tof_dtu;



/* 获取Tx resp发时间戳&Rx final接受时间戳. Retrieve response transmission and final reception timestamps. */

resp_tx_ts = get_tx_timestamp_u64();

final_rx_ts = get_rx_timestamp_u64();



/* Get timestamps embedded in the final message. */

final_msg_get_ts(&rx_buffer[FINAL_MSG_POLL_TX_TS_IDX], &poll_tx_ts);

final_msg_get_ts(&rx_buffer[FINAL_MSG_RESP_RX_TS_IDX], &resp_rx_ts);

final_msg_get_ts(&rx_buffer[FINAL_MSG_FINAL_TX_TS_IDX], &final_tx_ts);



/* Compute time of flight. 32-bit subtractions give correct answers even if clock has wrapped. See NOTE 12 below. */

poll_rx_ts_32 = (uint32_t)poll_rx_ts;

resp_tx_ts_32 = (uint32_t)resp_tx_ts;

final_rx_ts_32 = (uint32_t)final_rx_ts;

Ra = (double)(resp_rx_ts - poll_tx_ts);

Rb = (double)(final_rx_ts_32 - resp_tx_ts_32);

Da = (double)(final_tx_ts - resp_rx_ts);

Db = (double)(resp_tx_ts_32 - poll_rx_ts_32);

tof_dtu = (int64_t)((Ra * Rb - Da * Db) / (Ra + Rb + Da + Db));



tof = tof_dtu * DWT_TIME_UNITS;



int16_t pdoa_val=dwt_readpdoa();

float degrees = ((float)pdoa_val / (1 << 11)) * 180 / M_PI;



float dist_m_local = (float)(tof * SPEED_OF_LIGHT);

float angle_d_local = 0.0f;



{

static uint8_t seq = 0;

result_t Res;

memset(&Res, 0, sizeof(Res));

Res.pdoa_raw_deg = degrees;

Res.dist_cm = dist_m_local * 100.0f;

pdoa2XY(&Res, (float)app.pConfig->s.pdoaOffset_deg);



int s = eff_slot;

if (s > 0 && s < MAX_TAG_SLOTS)

{

motionFilter(&Res.x_cm, &Res.y_cm, (uint16_t)s);

}



Res.addr16 = (uint16_t)(tag_mac & 0xFFFFU);

Res.rangeNum = seq++;

Res.resTime_us = portGetTickCnt();

Res.angle = atan2f(Res.x_cm, Res.y_cm) * (180.0f / (float)M_PI);

angle_d_local = Res.angle;

Res.clockOffset_pphm = 0;

Res.flag |= ((app.pConfig->s.pdoaOffset_deg == 0)?(1):(0))<<15;

Res.flag |= ((app.pConfig->s.rngOffset_mm == 0 )?(1):(0))<<14;

Res.acc_x = 0;

Res.acc_y = 0;

Res.acc_z = 0;

send_to_pc_twr(Res);



if (s > 0 && s < MAX_TAG_SLOTS)

{

g_tag_live[s].active = true;

g_tag_live[s].tag_mac = tag_mac;

g_tag_live[s].dist_m = Res.dist_cm / 100.0f;

g_tag_live[s].angle_deg = Res.angle;

g_tag_live[s].last_seen_ms = HAL_GetTick();



send_tag_data_to_esp32_uart(tag_mac,

g_tag_live[s].dist_m,

g_tag_live[s].angle_deg);

}

}

}

} //if STS good on the Final message reception

}

else

{

/* Clear RX error/timeout events in the DW3000 status register. */

dwt_write32bitreg(SYS_STATUS_ID, SYS_STATUS_ALL_RX_TO | SYS_STATUS_ALL_RX_ERR);

}

}

}





/*! ------------------------------------------------------------------------------------------------------------------

@fn ds_twr_sts_sdc_responder()
*

@brief Application entry point.
*

@param none
*

@return none
*/

static void format_tag_compact_line(char *out, size_t out_sz, int slot, uint32_t now)

{

if (slot <= 0 || slot >= MAX_TAG_SLOTS ||

!g_tag_live[slot].active ||

((now - g_tag_live[slot].last_seen_ms) >= 3000U))

{

snprintf(out, out_sz, "-------- --.-- --.-  ");

return;

}



tag_live_data_t *t = &g_tag_live[slot];



int d_cm = (int)(t->dist_m * 100.0f + 0.5f);

int d_int = d_cm / 100;

int d_frac = d_cm % 100;



float ang = -t->angle_deg;

int sign = (ang < 0.0f) ? -1 : 1;

float abs_ang = (ang < 0.0f) ? -ang : ang;

int a_int = (int)abs_ang;

int a_frac = (int)((abs_ang - a_int) * 10.0f + 0.5f);

if (a_frac >= 10) { a_int++; a_frac -= 10; }



snprintf(out, out_sz, "%08lX %d.%02d %s%d.%d ",

(unsigned long)t->tag_mac,

d_int, d_frac,

(sign < 0) ? "-" : "+", a_int, a_frac);

}



/* Quantas linhas por slot mostrar no OLED (ajuste conforme o tamanho da fonte e altura do display) */

#define OLED_MAX_TAG_LINES 4



static bool has_active_tags(uint32_t now_ms)
{
    for (int s = 1; s < MAX_TAG_SLOTS; s++)
    {
        if (g_tag_live[s].active && ((now_ms - g_tag_live[s].last_seen_ms) < 3000U))
        {
            return true;
        }
    }
    return false;
}

void display_active_tags_oled(void)
{
    static uint32_t last_oled_tick = 0;
    static int slot = 1;
    static bool showing_no_tag = true;
    uint32_t now = HAL_GetTick();

    if ((now - last_oled_tick) < 50U)
    {
        return;
    }
    last_oled_tick = now;

    if (!has_active_tags(now))
    {
        if (!showing_no_tag)
        {
            for (uint8_t r = 2; r <= 5; r++)
            {
                if (r == 3)
                {
                	   OLED_ShowStrCentered(4,"No Tag Detected.");
                }
                else
                {
                    OLED_ShowStrCentered(r, "                     ");
                }
            }
            showing_no_tag = true;
        }
        return;
    }

    if (showing_no_tag)
    {
        OLED_ShowStrCentered(3, "                     ");
        showing_no_tag = false;
        slot = 1;
    }

    int max_lines = OLED_MAX_TAG_LINES;
    if (MAX_TAG_SLOTS - 1 < max_lines)
    {
        max_lines = MAX_TAG_SLOTS - 1;
    }
    if (max_lines < 1)
    {
        return;
    }

    char line_buf[40];
    uint8_t row_y = (uint8_t)(1 + slot);

    format_tag_compact_line(line_buf, sizeof(line_buf), slot, now);
    OLED_ShowStr(0, row_y, (unsigned char *)line_buf);

    slot++;
    if (slot > max_lines)
    {
        slot = 1;
    }
}





int ds_twr_sts_sdc_responder(void)

{

int range_ok = 0;



//HalI2cInit("PDoA");



/* 串口输出应用名称. Display application name on LCD. */

_dbg_printf((unsigned char *)APP_NAME);



/* 配置SPI快速率. Configure SPI rate, DW3000 supports up to 38 MHz */

port_set_dw_ic_spi_fastrate();



/* 硬复位DW3000模块. Reset DW IC */

reset_DWIC(); /* Target specific drive of RSTn line into DW IC low for a period. */



Sleep(2); // Time needed for DW3000 to start up (transition from INIT_RC to IDLE_RC



/* 检查DW3000模块是否处于IDLE_RC */

while (!dwt_checkidlerc()) /* Need to make sure DW IC is in IDLE_RC before proceeding */

{ };



/* 初始化DW3000模块 */

if (dwt_initialise(DWT_DW_INIT) == DWT_ERROR)

{

_dbg_printf((unsigned char *)"INIT FAILED ");

while (1)

{ };

}



/* 配置DW3000信道参数. Configure DW IC. See NOTE 15 below. */

if(dwt_configure(&config)) /* if the dwt_configure returns DWT_ERROR either the PLL or RX calibration has failed the host should reset the device */

{

_dbg_printf((unsigned char *)"CONFIG FAILED ");

while (1)

{ };

}



/* 配置DW3000发送频谱参数. Configure the TX spectrum parameters (power, PG delay and PG count) */

dwt_configuretxrf(&txconfig_options);



/* 配置DW3000天线延迟参数. Apply default antenna delay value. See NOTE 1 below. */

dwt_setrxantennadelay(RX_ANT_DLY);

dwt_settxantennadelay(TX_ANT_DLY);



/* 使能DW3000发送/接受指示灯. Enabling LEDs here for debug so that for each TX the D1 LED will flash on DW3000 red eval-shield boards. */

dwt_setleds(DWT_LEDS_ENABLE | DWT_LEDS_INIT_BLINK) ;



/* 使能LNA&PA 端口. Next can enable TX/RX states output on GPIOs 5 and 6 to help debug, and also TX/RX LEDs

Note, in real low power applications the LEDs should not be used. */
dwt_setlnapamode(DWT_LNA_ENABLE | DWT_PA_ENABLE);



/* Garante que os endereços fixos das Tags existam na knownTagList */

/* Garante que os endereços fixos das Tags existam na knownTagList */

init_knownTagList();

add_tag_to_knownTagList(0x0000000000000001ULL, 0x0001U);

add_tag_to_knownTagList(0x0000000000000002ULL, 0x0002U);



tag_addr_slot_t *t1 = get_tag16_from_knownTagList(0x0001U);

tag_addr_slot_t *t2 = get_tag16_from_knownTagList(0x0002U);



if (!t2 && MAX_KNOWN_TAG_LIST_SIZE >= 2)

{

app.pConfig->knownTagList[1].slot = 2;

app.pConfig->knownTagList[1].addr16 = 0x0002U;

app.pConfig->knownTagList[1].addr64 = 0x0000000000000002ULL;

app.pConfig->knownTagList[1].multFast = app.pConfig->s.sfConfig.tag_mFast;

app.pConfig->knownTagList[1].multSlow = app.pConfig->s.sfConfig.tag_mSlow;

app.pConfig->knownTagList[1].mode = app.pConfig->s.sfConfig.tag_Mode;

t2 = get_tag16_from_knownTagList(0x0002U);

}



char dbg_buf[32];

snprintf(dbg_buf, sizeof(dbg_buf), "K:%u S1:%u S2:%u",

get_knownTagList_size(),

t1 ? t1->slot : 0,

t2 ? t2->slot : 0);

snprintf(dbg_buf, sizeof(dbg_buf), "M:%d S2:%u", MAX_KNOWN_TAG_LIST_SIZE, t2 ? t2->slot : 0);





_dbg_printf("基站配置成功\n");

app.pConfig->s.sfConfig.numSlots = 4;

app.pConfig->s.sfConfig.sfPeriod_ms = 50;



/* Loop forever responding to ranging req ests. */

/* Garante fundo preto limpo antes de iniciar o loop */



while (1)

{

static uint32_t last_uart_test_ms = 0;

if (HAL_GetTick() - last_uart_test_ms >= 1000U)

{

last_uart_test_ms = HAL_GetTick();

}

display_active_tags_oled();

ProcessUsbTx(); // 调用 USB 发送处理



/* 设置前导码超时. turn off preamble timeout as the responder does not know when the poll is coming. */

dwt_setpreambledetecttimeout(0);

/* 设置无接受超时时间. Clear reception timeout to start next ranging process. */

dwt_setrxtimeout(0);



/* 立即接受. Activate reception immediately. */

dwt_rxenable(DWT_START_RX_IMMEDIATE);



//uint32_t timeout = 100000;



/* 查询DW3000是否接受成功|接受超时|接受错误. Poll for reception of a frame or error/timeout. See NOTE 8 below. */

static bool was_active = false;
bool rx_aborted_for_oled = false;

/* 查询DW3000是否接受成功|接受超时|接受错误. Poll for reception of a frame or error/timeout. */
while (!((status_reg = dwt_read32bitreg(SYS_STATUS_ID)) & (SYS_STATUS_RXFCG_BIT_MASK | SYS_STATUS_ALL_RX_TO | SYS_STATUS_ALL_RX_ERR)))
{
	if (has_active_tags(HAL_GetTick()))
	{
		was_active = true;
	}
	else if (was_active)
	{
		was_active = false;
		dwt_forcetrxoff();
		rx_aborted_for_oled = true;
		break;
	}
}

if (rx_aborted_for_oled)
{
	App_Module_Sys_Work_Mode_Event();
	continue;
}

// _dbg_printf("dstwr1\n");

if (status_reg & SYS_STATUS_RXFCG_BIT_MASK)

{

uint32_t frame_len;

int16_t stsqual;



/* 清楚接受事件. Clear good RX frame event in the DW3000 status register. */

dwt_write32bitreg(SYS_STATUS_ID, SYS_STATUS_RXFCG_BIT_MASK);



// 检查STS质量. as STS mode is used, we only consider frames that are received with good STS quality

//if(dwt_readstsquality(&stsqual)) //if STS is good this will be true >= 0

{

/* 读取DW3000接收到的数据长度. A frame has been received, read it into the local buffer. */

frame_len = dwt_read32bitreg(RX_FINFO_ID) & FRAME_LEN_MAX_EX;

if (frame_len <= RX_BUF_LEN)

{

/* 读取DW3000接收到的数据.*/

dwt_readrxdata(rx_buffer, frame_len, 0);



// _dbg_printf("dstwr2\n");

}



/* Check that the frame is a poll sent by "DS TWR initiator" example.

As the sequence number field of the frame is not relevant, it is cleared to simplify the validation of the frame. */
rx_buffer[ALL_MSG_SN_IDX] = 0;





if(memcmp(rx_buffer, rx_blink_msg, ALL_MSG_COMMON_LEN) == 0)

{



// _dbg_printf("dstwr3\n");

discovery_process(rx_buffer, frame_len);





}

else if(memcmp(rx_buffer, rx_poll_msg, ALL_MSG_COMMON_LEN) == 0)

{

//_dbg_printf("dstwrdata\n");

ranging_process(rx_buffer, frame_len);

}

} //if STS good on the Poll message reception

}

else

{

/* Clear RX error/timeout events in the DW3000 status register. */

dwt_write32bitreg(SYS_STATUS_ID, SYS_STATUS_ALL_RX_TO | SYS_STATUS_ALL_RX_ERR);

}

// _dbg_printf("dstwr4\n");

App_Module_Sys_Work_Mode_Event();

}

}

#endif
