/*
 * StringConversion.c
 *
 *  Created on: Nov 28, 2026
 *      Author: ADMIN
 */

#include "StringConversion.h"

void Dec2String(uint32_t n, char *str)
{
    char temp[10];
    uint8_t i = 0;
    uint8_t j = 0;

    // Extract decimal digits
    do
    {
        temp[i] = (n % 10) + '0';
        n = n / 10;
        i++;
    }
    while (n != 0);

    // Reverse digit order
    while (i > 0)
    {
        i--;
        str[j] = temp[i];
        j++;
    }

    // Null termination
    str[j] = '\0';
}

void Fix2String(uint32_t n, char *str)
{
    if (n > 9999)
    {
        str[0] = '*';
        str[1] = '.';
        str[2] = '*';
        str[3] = '*';
        str[4] = '*';
        str[5] = '\0';

        return;
    }

    uint32_t integerPart = n / 1000;
    uint32_t fractionalPart = n % 1000;

    str[0] = integerPart + '0';
    str[1] = '.';

    str[2] = (fractionalPart / 100) + '0';
    str[3] = ((fractionalPart / 10) % 10) + '0';
    str[4] = (fractionalPart % 10) + '0';

    str[5] = ' ';
    str[6] = '\0';
}


