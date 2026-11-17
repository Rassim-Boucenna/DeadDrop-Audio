#include "audio.h"
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

double goertzel_energy(const int16_t *samples, size_t n, double target_freq) {
    int k = (int)(0.5 + ((double)n * target_freq) / (double)SAMPLE_RATE);
    double w = (2.0 * PI / (double)n) * (double)k;
    double coeff = 2.0 * cos(w);
    double q0 = 0.0, q1 = 0.0, q2 = 0.0;

    for (size_t i = 0; i < n; i++) {
        q0 = coeff * q1 - q2 + (double)samples[i];
        q2 = q1;
        q1 = q0;
    }
    return (q1 * q1 + q2 * q2 - q1 * q2 * coeff);
}

/* Énergie Goertzel normalisée par la puissance du signal (indépendante du volume) */
double goertzel_norm(const int16_t *samples, size_t n, double target_freq) {
    double sum_sq = 0.0;
    for (size_t i = 0; i < n; i++) {
        double s = (double)samples[i];
        sum_sq += s * s;
    }
    if (sum_sq < 1e-3) return 0.0;

    double energy = goertzel_energy(samples, n, target_freq);
    return energy / ((double)n * sum_sq);
}

int decode_audio(const char *input_filename, const char *key) {
    FILE *in_fp = stdin;
    bool close_file = false;

    if (input_filename && strcmp(input_filename, "-") != 0) {
        in_fp = fopen(input_filename, "rb");
        if (!in_fp) {
            perror("Erreur ouverture fichier audio d'entrée");
            return -1;
        }
        close_file = true;
    }

    size_t capacity = SAMPLE_RATE * 10; /* 10 secondes initiales */
    size_t total_samples = 0;
    int16_t *pcm = malloc(capacity * sizeof(int16_t));
    if (!pcm) {
        perror("malloc pcm échoué");
        if (close_file) fclose(in_fp);
        return -1;
    }

    /* Détection et saut du header WAV compatible avec stdin (sans fseek) */
    uint8_t hdr_buf[sizeof(wav_header_t)];
    size_t read_hdr = fread(hdr_buf, 1, sizeof(wav_header_t), in_fp);
    if (read_hdr > 0) {
        if (read_hdr == sizeof(wav_header_t) && memcmp(hdr_buf, "RIFF", 4) == 0) {
            /* C'est un fichier WAV : on ignore ces 44 octets d'en-tête */
        } else {
            /* Flux PCM brut (ex: pipe arecord) : on conserve ces octets */
            size_t samples_in_hdr = read_hdr / sizeof(int16_t);
            memcpy(pcm, hdr_buf, samples_in_hdr * sizeof(int16_t));
            total_samples += samples_in_hdr;
        }
    }

    /* Lecture du reste des échantillons PCM 16-bit */
    int16_t block[1024];
    size_t n_read = 0;
    while ((n_read = fread(block, sizeof(int16_t), 1024, in_fp)) > 0) {
        if (total_samples + n_read > capacity) {
            capacity *= 2;
            int16_t *new_pcm = realloc(pcm, capacity * sizeof(int16_t));
            if (!new_pcm) {
                perror("realloc pcm échoué");
                free(pcm);
                if (close_file) fclose(in_fp);
                return -1;
            }
            pcm = new_pcm;
        }
        memcpy(pcm + total_samples, block, n_read * sizeof(int16_t));
        total_samples += n_read;
    }

    if (close_file) fclose(in_fp);

    /* Décodage : Fenêtre glissante & Alignement fin de phase */
    size_t idx = 0;
    bool synced = false;
    size_t step = 110; /* ~2.5 ms */
    uint8_t *payload_buf = NULL;
    size_t payload_size = 0;

    while (synced || (idx + SYMBOL_SAMPLES * 2 <= total_samples)) {
        if (!synced) {
            double n_sync1 = goertzel_norm(pcm + idx, SYMBOL_SAMPLES, FREQ_SYNC);
            double n_sync2 = goertzel_norm(pcm + idx + SYMBOL_SAMPLES, SYMBOL_SAMPLES, FREQ_SYNC);

            if (n_sync1 > 0.30 && n_sync2 > 0.30) {
                /* Recherche du pic exact autour de la zone détectée */
                size_t best_i = idx;
                double best_val = n_sync1 + n_sync2;
                size_t search_start = (idx > 500) ? (idx - 500) : 0;
                size_t search_end = idx + SYMBOL_SAMPLES;

                if (search_end + SYMBOL_SAMPLES * 2 > total_samples) {
                    search_end = total_samples - SYMBOL_SAMPLES * 2;
                }

                for (size_t si = search_start; si < search_end; si += 5) {
                    double val = goertzel_norm(pcm + si, SYMBOL_SAMPLES, FREQ_SYNC) +
                                 goertzel_norm(pcm + si + SYMBOL_SAMPLES, SYMBOL_SAMPLES, FREQ_SYNC);
                    if (val > best_val) {
                        best_val = val;
                        best_i = si;
                    }
                }
                idx = best_i + SYMBOL_SAMPLES * 2;
                synced = true;
            } else {
                idx += step;
            }
        } else {
            /* Lecture symbole par symbole après synchronisation */
            size_t payload_cap = 64;
            payload_buf = malloc(payload_cap);
            if (!payload_buf) {
                perror("malloc payload_buf échoué");
                free(pcm);
                return -1;
            }
            payload_size = 0;
            bool frame_ended = false;

            while (idx + SYMBOL_SAMPLES <= total_samples) {
                uint8_t byte_val = 0;
                int bits_read = 0;

                for (int b = 0; b < 8; b++) {
                    if (idx + SYMBOL_SAMPLES > total_samples) {
                        frame_ended = true;
                        break;
                    }

                    const int16_t *s_block = pcm + idx;
                    idx += SYMBOL_SAMPLES;

                    double e0 = goertzel_norm(s_block, SYMBOL_SAMPLES, FREQ_BIT0);
                    double e1 = goertzel_norm(s_block, SYMBOL_SAMPLES, FREQ_BIT1);
                    double esync = goertzel_norm(s_block, SYMBOL_SAMPLES, FREQ_SYNC);

                    if (esync > 0.30 && esync > 2.0 * (e0 + e1)) {
                        frame_ended = true;
                        break;
                    }

                    int bit = (e1 > e0) ? 1 : 0;
                    byte_val = (byte_val << 1) | bit;
                    bits_read++;
                }

                if (frame_ended || bits_read < 8) break;

                /* Garantit toujours 1 octet de marge pour le '\0' final */
                if (payload_size + 1 >= payload_cap) {
                    payload_cap *= 2;
                    uint8_t *new_p = realloc(payload_buf, payload_cap);
                    if (!new_p) {
                        perror("realloc payload échoué");
                        free(payload_buf);
                        free(pcm);
                        return -1;
                    }
                    payload_buf = new_p;
                }
                payload_buf[payload_size++] = byte_val;
            }
            break;
        }
    }

    free(pcm);

    if (!synced || payload_size == 0) {
        fprintf(stderr, "Erreur : Synchronisation impossible ou signal absent.\n");
        free(payload_buf);
        return -1;
    }

    /* Déchiffrement optionnel */
    if (key && key[0] != '\0') {
        xor_crypt(payload_buf, payload_size, key);
    }

    /* Vérification d'intégrité CRC-8 */
    if (payload_size >= 2) {
        size_t msg_len = payload_size - 1;
        uint8_t received_crc = payload_buf[msg_len];
        uint8_t computed_crc = compute_crc8(payload_buf, msg_len);

        payload_buf[msg_len] = '\0';
        if (received_crc == computed_crc) {
            printf("%s\n", (char *)payload_buf);
            free(payload_buf);
            return 0;
        } else {
            fprintf(stderr, "Erreur : Contrôle CRC-8 invalide (calculé 0x%02X != reçu 0x%02X) — bruit ou mauvaise clé.\n",
                    computed_crc, received_crc);
            free(payload_buf);
            return -1;
        }
    }

    payload_buf[payload_size] = '\0';
    printf("%s\n", (char *)payload_buf);
    free(payload_buf);
    return 0;
}