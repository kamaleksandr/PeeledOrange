/****************** (C) COPYRIGHT 2010 Global Orient ***************************
 * File Name   : nv_crc.cpp
 * Date        :
 * Author      : Tomilov Y.P.
 * Description : crc.
 *******************************************************************************/

#include "common/nv_crc.h"
#include "stdlib.h"
//---------------------------------------------------------------------------------------------------------------------------
#define BITMASK(X) (1L << (X))

static uint32_t crc_reflect(uint32_t data, uint32_t width);

//---------------------------------------------------------------------------------------------------------------------------
// internal functions

static uint32_t crc_reflect(uint32_t data, uint32_t width) {
  uint32_t i;
  uint32_t t = data;

  for (i = 0; i < width; i++) {
    if (t & 1L)
      data |= BITMASK((width - 1) - i);
    else
      data &= ~BITMASK((width - 1) - i);

    t >>= 1;
  }

  return data;
}

//---------------------------------------------------------------------------------------------------------------------------

int32_t crc_generate_table(nv_crc_t* p_crc) {
  uint32_t topbit = BITMASK(p_crc->width - 1);
  uint32_t i;
  uint32_t j;
  uint32_t reg;

  if (!p_crc || !p_crc->p_tbl)
    return 1;

  for (i = 0; i < 256; i++) {
    reg = i;

    if (p_crc->refin == 1)
      reg = crc_reflect(reg, 8);

    reg <<= p_crc->width - 8;

    for (j = 0; j < 8; j++) {
      if (reg & topbit)
        reg = (reg << 1) ^ p_crc->poly;
      else
        reg <<= 1;
    }

    if (p_crc->refin == 1)
      reg = crc_reflect(reg, p_crc->width);

    reg &= (((1L << (p_crc->width - 1)) - 1L) << 1) | 1L;

    p_crc->p_tbl[i] = reg;
  }

  return 0;
}

//---------------------------------------------------------------------------------------------------------------------------
// external functions

int32_t nv_crc_init(
  nv_crc_t* p_crc,
  uint32_t width,
  uint32_t poly,
  uint32_t init,
  bool refin,
  bool refout,
  uint32_t xorout,
  bool use_tbl) {
  if (!p_crc || !poly)
    return 1;

  if (width != 8 && width != 16 && width != 32)
    return 1;

  p_crc->width = width;
  p_crc->poly = poly;
  p_crc->init = init;
  p_crc->refin = refin;
  p_crc->refout = refout;
  p_crc->xorout = xorout;
  p_crc->use_tbl = use_tbl;

  if (p_crc->use_tbl) {
    p_crc->p_tbl = 0;
    p_crc->p_tbl = (uint32_t*) malloc(256 * sizeof ( uint32_t));

    if (p_crc->p_tbl == 0)
      return 1;

    if (crc_generate_table(p_crc)) {
      free(p_crc->p_tbl);
      p_crc->p_tbl = 0;
      return 1;
    }
  }

  return 0;
}

//---------------------------------------------------------------------------------------------------------------------------

int32_t nv_crc_deinit(nv_crc_t* p_crc) {
  if (!p_crc)
    return 1;

  if (p_crc->use_tbl && p_crc->p_tbl)
    free(p_crc->p_tbl);

  p_crc->p_tbl = NULL;

  return 0;
}

//---------------------------------------------------------------------------------------------------------------------------

int32_t nv_crc_calc_start(nv_crc_t* p_crc, uint32_t *p_reg) {
  if (!p_crc || !p_reg)
    return 1;

  *p_reg = p_crc->init;

  return 0;
}

//---------------------------------------------------------------------------------------------------------------------------

int32_t nv_crc_calc(
  nv_crc_t* p_crc,
  uint8_t* p_data,
  uint32_t len,
  uint32_t* p_reg) {
  uint32_t i, j;
  uint32_t inbyte;
  uint32_t topbit;

  if (!p_crc || !p_data || !len || !p_reg)
    return 1;

  if (p_crc->use_tbl == 1 && !p_crc->p_tbl)
    return 1;

  if (p_crc->use_tbl == 1) {
    if (p_crc->refin == 0) {
      for (i = 0; i < len; i++)
        *p_reg = (*p_reg << 8) ^ p_crc->p_tbl[ ((*p_reg >> (p_crc->width - 8)) ^ *(p_data + i)) & 0xFFL ];
    } else {
      for (i = 0; i < len; i++)
        *p_reg = (*p_reg >> 8) ^ p_crc->p_tbl[ (*p_reg ^ *(p_data + i)) & 0xFFL ];
    }
  } else {
    topbit = BITMASK(p_crc->width - 1);

    for (i = 0; i < len; i++) {
      inbyte = *(p_data + i);

      if (p_crc->refin == 1)
        inbyte = crc_reflect(inbyte, 8);

      *p_reg ^= (inbyte << (p_crc->width - 8));

      for (j = 0; j < 8; j++) {
        if (*p_reg & topbit)
          *p_reg = (*p_reg << 1) ^ p_crc->poly;
        else
          *p_reg <<= 1;
      }
    }
  }

  *p_reg &= (((1L << (p_crc->width - 1)) - 1L) << 1) | 1L;

  return 0;
}

//---------------------------------------------------------------------------------------------------------------------------

int32_t nv_crc_calc_stop(nv_crc_t* p_crc, uint32_t* p_reg) {
  if (!p_crc || !p_reg)
    return 1;

  if (p_crc->use_tbl == 1) {
    if (p_crc->refin != p_crc->refout)
      *p_reg = crc_reflect(*p_reg, p_crc->width);
  } else {
    if (p_crc->refout == 1)
      *p_reg = crc_reflect(*p_reg, p_crc->width);
  }

  *p_reg ^= p_crc->xorout;
  *p_reg &= (((1L << (p_crc->width - 1)) - 1L) << 1) | 1L;

  return 0;
}

//---------------------------------------------------------------------------------------------------------------------------
