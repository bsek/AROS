/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: ARM PrimeCell PL031 real time clock
*/

#ifndef PL031_H
#define PL031_H

/* Word indices: the counter is seconds since 1970 */
#define PL031_DR    0       /* data, read only */
#define PL031_LR    2       /* load */
#define PL031_CR    3       /* control */

#define PL031_CR_START  1

/* 1970-01-01 to 1978-01-01, the AROS epoch */
#define PL031_EPOCH_OFFSET  252460800UL

#endif /* PL031_H */
