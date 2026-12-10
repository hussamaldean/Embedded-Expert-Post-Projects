/*
 * neo6m_gps.h
 *
 *  Created on: Dec 9, 2026
 *      Author: hussamaldean
 */

#ifndef NEO6M_GPS_H_
#define NEO6M_GPS_H_

#include "main.h"
#include <stdint.h>

typedef struct {
    /* Position */
    float latitude;          /* decimal degrees, negative = South */
    float longitude;         /* decimal degrees, negative = West  */
    float altitude;          /* metres above mean sea level       */

    /* Motion */
    float speed_kmh;
    float course_deg;

    /* Quality */
    float   hdop;
    uint8_t fix_quality;     /* 0 = none, 1 = GPS, 2 = DGPS       */
    uint8_t satellites;

    /* UTC time / date */
    uint8_t  hours;
    uint8_t  minutes;
    uint8_t  seconds;
    uint8_t  day;
    uint8_t  month;
    uint16_t year;

    /* Flags */
    uint8_t is_valid_location;
    uint8_t is_valid_time;
} NEO6M_Data_t;

/* Starts circular DMA reception on the given UART. */
void GPS_Init(UART_HandleTypeDef *huart);

/* Call from the main loop: assembles and parses received sentences. */
void GPS_Process(void);

/* Latest parsed data (updated only inside GPS_Process). */
const NEO6M_Data_t *GPS_GetData(void);

#endif /* NEO6M_GPS_H_ */
