#include "audio.h"
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LEAD_IN_SAMPLES (SAMPLE_RATE / 5)

uint8_t compute_crc8(const uint8_t *data, size_t len) {
    uint8_t crc = 0x00;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            if (crc & 0x80) {
                crc = (crc << 1) ^ 0x07; /* Polynôme CRC-8-CCITT (x^8 + x^2 + x + 1) */
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

void xor_crypt(uint8_t *data, size_t len, const char *key) {
    if (!key || key[0] == '\0') return;
    size_t key_len = strlen(key);
    for (size_t i = 0; i < len; i++) {
        data[i] ^= (uint8_t)key[i % key_len];
    }
}

static void generate_symbol(int16_t *out_buf, double freq) {
    for (size_t i = 0; i < SYMBOL_SAMPLES; i++) {
        double env = 1.0;
        if (i < FADE_SAMPLES) {
            env = (double)i / (double)FADE_SAMPLES;
        } else if (i >= SYMBOL_SAMPLES - FADE_SAMPLES) {
            env = (double)(SYMBOL_SAMPLES - 1 - i) / (double)FADE_SAMPLES;
        }
        double angle = 2.0 * PI * freq * (double)i / (double)SAMPLE_RATE;
        out_buf[i] = (int16_t)(env * AMPLITUDE * sin(angle));
    }
}

int encode_message(const char *message, const char *output_filename, const char *key) {
    if (!message || message[0] == '\0') {
        fprintf(stderr, "Erreur : Message vide.\n");
        return -1;
    }

    size_t msg_len = strlen(message);
    size_t payload_len = msg_len + 1; /* Payload = Message + Octet CRC-8 */
    uint8_t *payload = malloc(payload_len);
    if (!payload) {
        perror("malloc payload échoué");
        return -1;
    }

    memcpy(payload, message, msg_len);
    payload[msg_len] = compute_crc8((const uint8_t *)message, msg_len);

    if (key && key[0] != '\0') {
        xor_crypt(payload, payload_len, key);
    }

    size_t num_symbols = 2 + (payload_len * 8) + 1; /* 2 SYNC + Bits Payload + 1 SYNC */
    size_t total_samples = LEAD_IN_SAMPLES + (num_symbols * SYMBOL_SAMPLES);
    uint32_t data_bytes = (uint32_t)(total_samples * sizeof(int16_t));

    wav_header_t header;
    memcpy(header.riff_tag, "RIFF", 4);
    header.riff_size = 36 + data_bytes;
    memcpy(header.wave_tag, "WAVE", 4);
    memcpy(header.fmt_tag, "fmt ", 4);
    header.fmt_size = 16;
    header.audio_format = 1;
    header.num_channels = 1;
    header.sample_rate = SAMPLE_RATE;
    header.byte_rate = SAMPLE_RATE * 1 * sizeof(int16_t);
    header.block_align = sizeof(int16_t);
    header.bits_per_sample = 16;
    memcpy(header.data_tag, "data", 4);
    header.data_size = data_bytes;

    FILE *out_fp = stdout;
    bool close_file = false;

    if (output_filename && strcmp(output_filename, "-") != 0) {
        out_fp = fopen(output_filename, "wb");
        if (!out_fp) {
            perror("Erreur ouverture fichier WAV");
            free(payload);
            return -1;
        }
        close_file = true;
    }

    int status = 0;

    /* Écriture de l'en-tête WAV */
    if (fwrite(&header, sizeof(wav_header_t), 1, out_fp) != 1) {
        fprintf(stderr, "Erreur écriture header WAV.\n");
        status = -1;
        goto cleanup;
    }

    /* 0. Silence initial de 200ms pour réveiller le haut-parleur/micro */
    int16_t silence_buf[LEAD_IN_SAMPLES];
    memset(silence_buf, 0, sizeof(silence_buf));
    if (fwrite(silence_buf, sizeof(int16_t), LEAD_IN_SAMPLES, out_fp) != LEAD_IN_SAMPLES) {
        status = -1;
        goto cleanup;
    }

    int16_t sym_buf[SYMBOL_SAMPLES];

    /* 1. Émission de 2 symboles SYNC (Début de trame) */
    generate_symbol(sym_buf, FREQ_SYNC);
    if (fwrite(sym_buf, sizeof(int16_t), SYMBOL_SAMPLES, out_fp) != SYMBOL_SAMPLES ||
        fwrite(sym_buf, sizeof(int16_t), SYMBOL_SAMPLES, out_fp) != SYMBOL_SAMPLES) {
        status = -1;
        goto cleanup;
    }

    /* 2. Émission des bits du Payload (MSB first) */
    for (size_t i = 0; i < payload_len; i++) {
        uint8_t byte_val = payload[i];
        for (int b = 7; b >= 0; b--) {
            int bit = (byte_val >> b) & 1;
            double freq = (bit == 1) ? FREQ_BIT1 : FREQ_BIT0;
            generate_symbol(sym_buf, freq);
            if (fwrite(sym_buf, sizeof(int16_t), SYMBOL_SAMPLES, out_fp) != SYMBOL_SAMPLES) {
                status = -1;
                goto cleanup;
            }
        }
    }

    /* 3. Émission de 1 symbole SYNC (Fin de trame) */
    generate_symbol(sym_buf, FREQ_SYNC);
    if (fwrite(sym_buf, sizeof(int16_t), SYMBOL_SAMPLES, out_fp) != SYMBOL_SAMPLES) {
        status = -1;
        goto cleanup;
    }

cleanup:
    if (status != 0) {
        fprintf(stderr, "Erreur lors de l'écriture des données audio.\n");
    }
    if (close_file) {
        fclose(out_fp);
    }
    free(payload);
    return status;
}