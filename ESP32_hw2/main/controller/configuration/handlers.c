#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../device/LED/LED.h"
#include "../../device/relay/relay.h"

#include "../../controller/hysteresis/hysteresis.h"
#include "../../controller/configuration/storage.h"
#include "../../controller/estimator/estimator.h"

#include "../../config.h"
#include "../../device/RFM12/include/RFM12.h"

/*
 * Return the value of a "name=value" field in an application/x-www-form-urlencoded
 * body, or NULL when the field is absent.
 *
 * The body is NUL-terminated (guaranteed by http_post_handler). A match is only
 * accepted at the beginning of a field (start of string or right after '&'), so
 * "xtmptargetname=..." can never be taken for "tmptargetname".
 */
static const char* form_value(const char* data, const char* name)
{
    if(data == NULL || name == NULL) {
        return NULL;
    }

    const size_t nameLen = strlen(name);
    const char* field = data;

    while(field != NULL && *field != '\0') {
        if(strncmp(field, name, nameLen) == 0 && field[nameLen] == '=') {
            return field + nameLen + 1;
        }
        field = strchr(field, '&');
        if(field != NULL) {
            field++;
        }
    }

    return NULL;
}

/*
 * Parse a numeric field and check it against [min, max].
 * Returns false (and leaves *out untouched) when the field is missing,
 * not convertible, or out of range. NaN and +/-inf are rejected because the
 * range comparison is always false for them.
 */
static bool parse_double_field(const char* data, const char* name, double min, double max, double* out)
{
    const char* value = form_value(data, name);
    if(value == NULL || out == NULL) {
        return false;
    }

    char* end = NULL;
    const double parsed = strtod(value, &end);
    if(end == value) {
        return false;
    }
    if(!(parsed >= min && parsed <= max)) {
        return false;
    }

    *out = parsed;
    return true;
}

/*
 * Parse an unsigned integer field and check it against [min, max].
 * Returns false (and leaves *out untouched) on missing/invalid input.
 */
static bool parse_uint_field(const char* data, const char* name, unsigned int min, unsigned int max, unsigned int* out)
{
    const char* value = form_value(data, name);
    if(value == NULL || out == NULL) {
        return false;
    }

    char* end = NULL;
    const long parsed = strtol(value, &end, 10);
    if(end == value) {
        return false;
    }
    if(parsed < (long)min || parsed > (long)max) {
        return false;
    }

    *out = (unsigned int)parsed;
    return true;
}

void http_post_handler_time_date(const char* uri, const char* data)
{
    if(data == NULL) {
        return;
    }

    printf("POST %s : %s\n", uri, data);

    unsigned int day, hour, minute;
    if(!parse_uint_field(data, "day", 0, 6, &day)
        || !parse_uint_field(data, "hour", 0, 23, &hour)
        || !parse_uint_field(data, "minute", 0, 59, &minute)) {
        printf("POST %s : parametres invalides, mise a l'heure ignoree\n", uri);
        return;
    }

    struct time t;
    t.day = (char)day;
    t.hour = (char)hour;
    t.minute = (char)minute;

    printf("SET hour=%d, minute=%d, day=%d\n", t.hour, t.minute, t.day);

    set_current_time(t);
}

void http_post_handler_heat(const char* uri, const char* data)
{
    // tmptargetname=20
    if(data == NULL) {
        return;
    }

    printf("POST %s : %s\n", uri, data);

    double target_temperature;
    if(!parse_double_field(data, "tmptargetname", -50.0, 100.0, &target_temperature)) {
        printf("POST %s : consigne invalide, ignoree\n", uri);
        return;
    }

    printf("Chauffe immédiate : %f\n", target_temperature);

    hysteresis_set_target(target_temperature);
}

void http_post_handler_temperature(const char* uri, const char* data)
{
    if(data == NULL) {
        return;
    }

    printf("POST %s : %s\n", uri, data);

    // tmptargetpresencename=19&tmptargetabsencename=17

    double target_temperature_presence;
    double target_temperature_absence;
    if(!parse_double_field(data, "tmptargetpresencename", -50.0, 100.0, &target_temperature_presence)
        || !parse_double_field(data, "tmptargetabsencename", -50.0, 100.0, &target_temperature_absence)) {
        printf("POST %s : consignes invalides, ignorees\n", uri);
        return;
    }

    printf("Consigne presence: %f\n", target_temperature_presence);
    printf("Consigne absence: %f\n", target_temperature_absence);

    set_temperature_target(target_temperature_presence, target_temperature_absence);
}

void http_post_handler_presence(const char* uri, const char* data)
{
    if(data == NULL) {
        return;
    }

    printf("POST %s : %s\n", uri, data);

    set_presence_array_from_string(data);
    // h0a=7&m0a=00&h0b=8&m0b=30&h0c=18&m0c=00&h0d=22&m0d=00&h1a=7&m0a=00&h1b=8&m0b=30&h1c=18&m0c=00&h1d=22&m0d=00&h2a=7&m0a=00&h2b=8&m0b=30&h2c=18&m0c=00&h2d=22&m0d=00&h3a=7&m0a=00&h3b=8&m0b=30&h3c=18&m0c=00&h3d=22&m0d=00&h4a=7&m0a=00&h4b=8&m0b=30&h4c=18&m0c=00&h4d=22&m0d=00&h5a=7&m0a=00&h5b=8&m0b=30&h5c=18&m0c=00&h5d=22&m0d=00&h6a=7&m0a=00&h6b=8&m0b=30&h6c=18&m0c=00&h6d=22&m0d=00
}

void pushbutton_black_handler(void * args)
{
    //led_set_level(THERMOSTAT_LED_GPIO, true); // off

    double temperatureAbsence;
    get_temperature_target(NULL, &temperatureAbsence);
    hysteresis_set_target(temperatureAbsence);
}

void pushbutton_red_handler(void * args)
{
    //led_set_level(THERMOSTAT_LED_GPIO, false); // on

    double temperaturePresence;
    get_temperature_target(&temperaturePresence, NULL);
    hysteresis_set_target(temperaturePresence);
}

#define RESPONSE_BUFFER_SIZE (2*4096 + 1024)
char str[RESPONSE_BUFFER_SIZE];
const char* http_get_handler(const char* uri)
{
    printf("Request page [%s]\n", uri);

    if(strcmp(uri, "/temp") == 0) {
        double tmp;
        get_temperature(&tmp);
        sprintf(str, "%.2f\n", tmp);

    } else if(strcmp(uri, "/target") == 0) {
        double tmp = hysteresis_get_target();
        sprintf(str, "%.2f\n", tmp);

    } else if(strcmp(uri, "/target_presence") == 0) {
        double presence = 0, absence = 0;
        get_temperature_target(&presence, &absence);
        sprintf(str, "%.2f\n", presence);

    } else if(strcmp(uri, "/target_absence") == 0) {
        double presence = 0, absence = 0;
        get_temperature_target(&presence, &absence);
        sprintf(str, "%.2f\n", absence);

    } else if(strcmp(uri, "/debug") == 0) {
        struct time t = get_current_time();
        struct time next_start = presence_get_next_start(t);
        double temperature;
        get_temperature(&temperature);
        stats_record_s r = stats_get_last_record();

        unsigned nbHeat = 0;

        stats_record_s *part1;
        unsigned int sizePart1;
        stats_record_s *part2;
        unsigned int sizePart2;

        stats_get_all_records(&part1, &sizePart1, &part2, &sizePart2);

        str[0] = 0;

        for(int partNum = 0; partNum < 2; partNum++) {
            unsigned int sizePart = 0;
            stats_record_s* part = NULL;

            switch(partNum) {
                case 0:
                    sizePart = sizePart1;
                    part = part1;
                    break;
                case 1:
                    sizePart = sizePart2;
                    part = part2;
                    break;
            }

            for(int i=0; i<sizePart; i++) {
                stats_record_s* p = &part[i];
                nbHeat += p->heat;
            }
        }

        double k = 100.0 * ((double)nbHeat / (sizePart1 + sizePart2));

        sprintf(str,
            "%s Temperature: %.2f\nTarget temperature: %.2f\n Slope: %.2f degrees/hour\nCurrent time: %2d:%2d day=%d\nNext start: %2d:%2d day=%d C=%.2f\n",
            r.heat?"(CHAUFFE)":"",
            temperature,
            r.targetTemperature,
            r.slope,
            t.hour, t.minute, t.day,
            next_start.hour, next_start.minute, next_start.day,
            k
        );
    } else if(strcmp(uri, "/stats") == 0) {
        stats_record_s *part1;
        unsigned int sizePart1;
        stats_record_s *part2;
        unsigned int sizePart2;

        stats_get_all_records(&part1, &sizePart1, &part2, &sizePart2);

        str[0] = 0;

        unsigned int pos = 0;
        for(int partNum = 0; partNum < 2; partNum++) {
            unsigned int sizePart = 0;
            stats_record_s* part = NULL;

            switch(partNum) {
                case 0:
                    sizePart = sizePart1;
                    part = part1;
                    break;
                case 1:
                    sizePart = sizePart2;
                    part = part2;
                    break;
            }

            for(int i=0; i<sizePart; i++) {
                stats_record_s* p = &part[i];

                /* snprintf instead of sprintf: the old code wrote the record
                 * first and only checked the remaining space afterwards, so a
                 * long series could overflow str by a few bytes. */
                const int room = (int)RESPONSE_BUFFER_SIZE - (int)pos;
                if(room <= 1) {
                    return str;
                }
                const int written = snprintf(&str[pos], (size_t)room,
                        "%.2f,%d,%d,%d,", p->temperature, p->time.hour, p->time.minute, p->heat);
                if(written < 0 || written >= room) {
                    /* Not enough room for this record: keep what fits. */
                    str[pos] = 0;
                    return str;
                }
                pos += (unsigned int)written;
            }
        }
    } else if(strcmp(uri, "/presence") == 0) {
        get_presence_array(str);

    } else if(strcmp(uri, "/") == 0) {

        // TODO on pourrait optimiser ici en évitant de tout charger en mémoire
        // avant d'envoyer. Mais plutôt créer un handler pour le GET qui fait
        // les lectures et les sends en même temps.

        // Open for reading hello.txt
        FILE* f = fopen("/spiffs/index.html", "r");

        if (f == NULL) {
            return "ERROR failed to open file.";
        }

        // Read file
        const unsigned int chunkSizeBytes = 32;
        size_t pos = 0;
        size_t readSize = 0;
        do {
            /* Keep one byte for the terminating NUL and check the bounds
             * *before* reading: the old version wrote a whole chunk and only
             * checked afterwards, overflowing str by up to 31 bytes. */
            const size_t room = RESPONSE_BUFFER_SIZE - 1 - pos;
            if(room == 0) {
                printf("File too long.");
                break;
            }
            const size_t toRead = room < chunkSizeBytes ? room : chunkSizeBytes;
            readSize = fread(&str[pos], 1, toRead, f);
            pos += readSize;
        } while(readSize == chunkSizeBytes);

        str[pos] = 0;

        fclose(f);

        return str;
    }

    return str;
}

void rfm12_receive_handler(unsigned char* bufRX)
{
    printf("rfm12_receive_handler\n");

#if defined(__linux__) || OSX
    uint recu = 0;
    recu = bufRX[0];
    printf("hardRFM12[%i] recu : %i octets : ", __LINE__, recu);
    for(int i=0; i<SIZE_DATA; i++) {
        printf("0x%02X ", bufRX[i+1]);
    }
    printf("\n");
#endif

    // ======== module S_RFM_1	: LED
    if(strncmp((char*)bufRX+RFM_ID, S_RFM_1, 5) == 0)	{
        // bool active = bufRX[RFM_DATA] ? 1 : 0;
        return;
    }
    // ======== module S_RFM_2	: DS18B20
    else if(strncmp((char*)bufRX+RFM_ID, S_RFM_2, 5) == 0)	{ // SE_12
        float result = 0.0f;
        int16_t raw = (bufRX[RFM_DATA+1] << 8) | bufRX[RFM_DATA];
        result = raw / 16.0f;

        printf("DS18B20 temperature recue %f °C\r", result);

        set_temperature(result);
    }
}

