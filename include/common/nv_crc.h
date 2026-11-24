/****************** (C) COPYRIGHT 2010 Global Orient ***************************
 * File Name   : nv_crc.h
 * Date        :
 * Author      : Tomilov Y.P.
 * Description : crc.
 *******************************************************************************/
#ifndef nv_crc_h
#define nv_crc_h

#include <stdint.h>
//---------------------------------------------------------------------------------------------------------------------------

typedef struct {
  uint32_t width; // Width in bits [8,16,32]
  uint32_t poly; // Polinom
  uint32_t init; // Initial register value
  bool refin; // Reflect input bytes?
  bool refout; // Reflect output CRC?
  uint32_t xorout; // XOR this to output CRC
  bool use_tbl;
  uint32_t* p_tbl;
}
nv_crc_t;

//---------------------------------------------------------------------------------------------------------------------------
// external functions
//

int32_t nv_crc_init(
    nv_crc_t* p_crc,
    uint32_t width,
    uint32_t poly,
    uint32_t init,
    bool refin,
    bool refout,
    uint32_t xorout,
    bool use_tbl);

int32_t nv_crc_deinit(nv_crc_t* p_crc);

int32_t nv_crc_calc_start(
    nv_crc_t* p_crc,
    uint32_t* p_reg);

int32_t nv_crc_calc(
    nv_crc_t* p_crc,
    uint8_t* p_data,
    uint32_t len,
    uint32_t* p_reg);

int32_t nv_crc_calc_stop(
    nv_crc_t* p_crc,
    uint32_t* p_reg);

//---------------------------------------------------------------------------------------------------------------------------

#define nv_crc_init_CRC_8_CCITT(p_crc,use_tbl) \
  nv_crc_init((p_crc),8,0x00000007,0xABCDEF01,0,0,0x00000000,(use_tbl))

#define nv_crc_init_CRC_16_CCITT(p_crc,use_tbl) \
  nv_crc_init((p_crc),16,0x00001021,0xABCDEF01,0,0,0x00000000,(use_tbl))

#define nv_crc_init_CRC_32( p_crc, use_tbl ) \
  nv_crc_init( (p_crc), 32, 0x04C11DB7, 0xFFFFFFFF, 1, 1, 0xFFFFFFFF, (use_tbl) )

#define nv_crc_calc_single(p_crc,p_buf,sz_buf,p_rez)  \
  nv_crc_calc_start( p_crc, p_rez );                  \
  nv_crc_calc( p_crc, p_buf, sz_buf, p_rez );         \
  nv_crc_calc_stop( p_crc, p_rez )

//---------------------------------------------------------------------------------------------------------------------------

#endif //nv_crc_h
