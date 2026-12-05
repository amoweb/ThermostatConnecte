#include "estimator.h"

#include <stdio.h>

#define SLOPE_HISTORY_LENGTH 5

struct estimator {
    double slopeHistory[SLOPE_HISTORY_LENGTH];
    unsigned int slopeHistoryIndex;
    unsigned int slopeHistoryCount;

    double temperature1;
    struct time time1;

    double temperature2;
    struct time time2;

    bool pre_heat;
};

static struct estimator p_;

static int min_temperature_delta = 1;
static double slope_min = 0.3;
static double slope_max = 4;
static double slope_default = 0.6;

void estimator_init()
{
    p_.slopeHistoryIndex = 0;
    p_.slopeHistoryCount = 0;

    p_.time1.day = 0;
    p_.time1.hour = 0;
    p_.time1.minute = 0;
    p_.time2.day = 0;
    p_.time2.hour = 0;
    p_.time2.minute = 0;
    p_.pre_heat = false;
}

void estimator_step(double temperature, bool heat, struct time currentTime)
{
    // Heat start
    if(heat && !p_.pre_heat) {
        p_.time1 = currentTime;
        p_.temperature1 = temperature;

        printf("Estimation t1: %2d:%2d day=%d : %2.f degrees\n", p_.time1.hour, p_.time1.minute, p_.time1.day, p_.temperature1);
    }

    if(!heat && p_.pre_heat) {
        p_.time2 = currentTime;
        p_.temperature2 = temperature;

        printf("Estimation t1: %2d:%2d day=%d : %2.f degrees\n", p_.time1.hour, p_.time1.minute, p_.time1.day, p_.temperature1);
        printf("Estimation t2: %2d:%2d day=%d : %2.f degrees\n", p_.time2.hour, p_.time2.minute, p_.time2.day, p_.temperature2);

        unsigned int delta_minute = time_duration_minute(p_.time1, p_.time2);

        double delta_temperature = p_.temperature2 - p_.temperature1;

        if(delta_minute > 0 && delta_temperature >= min_temperature_delta) {
            double slope = delta_temperature / (delta_minute / 60.0);
            printf("Estimator: %.2f degree/hour\n", slope);
    
            p_.slopeHistory[p_.slopeHistoryIndex] = slope;

            p_.slopeHistoryIndex = (p_.slopeHistoryIndex + 1) % SLOPE_HISTORY_LENGTH;
            if(p_.slopeHistoryCount < SLOPE_HISTORY_LENGTH) {
                p_.slopeHistoryCount++;
            }
        }
    }

    p_.pre_heat = heat;
}

double estimator_get_slope()
{
    if(p_.slopeHistoryCount == 0) {
        return slope_default;
    }

    double sorted[SLOPE_HISTORY_LENGTH];
    for(unsigned int i = 0; i < p_.slopeHistoryCount; i++) {
        sorted[i] = p_.slopeHistory[i];
    }

    // Sort the measured slopes to reject one extreme cycle.
    for(unsigned int i = 0; i < p_.slopeHistoryCount; i++) {
        for(unsigned int j = i + 1; j < p_.slopeHistoryCount; j++) {
            if(sorted[j] < sorted[i]) {
                double tmp = sorted[i];
                sorted[i] = sorted[j];
                sorted[j] = tmp;
            }
        }
    }

    // Stay conservative with fewer than three measurements.
    // With enough history, use the second-smallest slope.
    double s = (p_.slopeHistoryCount < 3) ? sorted[0] : sorted[1];

    // Clipping
    if(s < slope_min) {
        return slope_min;
    } else if(s > slope_max) {
        return slope_max;
    } else {
        return s;
    }
}

void estimator_test()
{
    estimator_init();

    struct time t;
    double slope;

    slope = estimator_get_slope();
    if(slope != slope_default) {
        printf("FAIL initial\n");
        while(true)
            ;
    }

    t.day = 0; t.hour = 1; t.minute = 0;
    estimator_step(17, true, t);

    t.day = 0; t.hour = 2; t.minute = 0;
    estimator_step(19, false, t);

    slope = estimator_get_slope();
    printf("slope 1 = %f\n", slope);
    if(estimator_get_slope() != 2) {
        printf("FAIL 1\n");
        while(true)
            ;
    }

    // A zero-duration cycle must not alter the partially-filled history.
    t.day = 0; t.hour = 2; t.minute = 30;
    estimator_step(17, true, t);
    estimator_step(19, false, t);

    t.day = 0; t.hour = 4; t.minute = 0;
    estimator_step(18, true, t);

    t.day = 0; t.hour = 4; t.minute = 30;
    estimator_step(20, false, t);
    
    slope = estimator_get_slope();
    printf("slope 2 = %f\n", slope);
    if(slope != 2) {
        printf("FAIL 2\n");
        while(true)
            ;
    }

    // Third measurement: the second-smallest of 2, 4 and 3 is 3.
    t.day = 0; t.hour = 6; t.minute = 0;
    estimator_step(17, true, t);

    t.day = 0; t.hour = 7; t.minute = 0;
    estimator_step(20, false, t);

    slope = estimator_get_slope();
    printf("slope 3 = %f\n", slope);
    if(slope != 3) {
        printf("FAIL 3\n");
        while(true)
            ;
    }

    // One slow cycle is rejected: the second-smallest of 2, 4, 3 and 0.5 is 2.
    t.day = 0; t.hour = 8; t.minute = 0;
    estimator_step(16, true, t);

    t.day = 0; t.hour = 12; t.minute = 0;
    estimator_step(18, false, t);

    slope = estimator_get_slope();
    printf("slope 4 = %f\n", slope);
    if(slope != 2) {
        printf("FAIL 4\n");
        while(true)
            ;
    }

    // Two slow cycles are significant: the second-smallest is now 1.
    t.day = 0; t.hour = 14; t.minute = 0;
    estimator_step(17, true, t);

    t.day = 0; t.hour = 16; t.minute = 0;
    estimator_step(19, false, t);

    slope = estimator_get_slope();
    printf("slope 5 = %f\n", slope);
    if(slope != 1) {
        printf("FAIL 5\n");
        while(true)
            ;
    }

    printf("Test OK\n");
}

