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
            perror("Erreur ouverture fichier d'entrée");
            return -1;
        }
        close_file = true;
    }

    /* Fenêtre glissante de 2 symboles (2 x 2646 = 5292 échantillons) */
    size_t win_size = SYMBOL_SAMPLES * 2;
    int16_t *win = malloc(win_size * sizeof(int16_t));
    if (!win) {
        perror("malloc win échoué");
        if (close_file) fclose(in_fp);
        return -1;
    }

    /* Détection et saut du header WAV compatible avec stdin (sans fseek) */
    size_t preloaded_samples = 0;
    uint8_t hdr_buf[sizeof(wav_header_t)];
    size_t read_hdr = fread(hdr_buf, 1, sizeof(wav_header_t), in_fp);
    if (read_hdr > 0) {
        if (read_hdr == sizeof(wav_header_t) && memcmp(hdr_buf, "RIFF", 4) == 0) {
            /* Header WAV valide ignoré */
        } else {
            /* Flux PCM brut (stdin) : on conserve ces échantillons dans la fenêtre */
            preloaded_samples = read_hdr / sizeof(int16_t);
            memcpy(win, hdr_buf, preloaded_samples * sizeof(int16_t));
        }
    }

    /* Remplissage initial du reste de la fenêtre */
    size_t to_read = win_size - preloaded_samples;
    if (fread(win + preloaded_samples, sizeof(int16_t), to_read, in_fp) < to_read) {
        free(win);
        if (close_file) fclose(in_fp);
        return -1;
    }

    fprintf(stderr, "[*] Écoute acoustique en continu... (Ctrl+C pour arrêter)\n");

    const size_t STEP = 110;      /* Pas de balayage rapide (~2.5 ms) */
    const size_t FINE_STEP = 10;  /* Pas de verrouillage de phase (~0.2 ms) */
    int valid_frames = 0;

    while (1) {
        /* 1. Détection du préambule SYNC-SYNC  */
        double n1 = goertzel_norm(win, SYMBOL_SAMPLES, FREQ_SYNC);
        double n2 = goertzel_norm(win + SYMBOL_SAMPLES, SYMBOL_SAMPLES, FREQ_SYNC);
        double b1 = goertzel_norm(win, SYMBOL_SAMPLES, FREQ_BIT0) +
                    goertzel_norm(win, SYMBOL_SAMPLES, FREQ_BIT1);
        if (n1 > 0.12 && n2 > 0.12 && n1 > 3.0 * b1) {
            /* Recherche du pic exact de synchronisation avant de commencer les bits */
            double best_val = n1 + n2;
            while (1) {
                memmove(win, win + FINE_STEP, (win_size - FINE_STEP) * sizeof(int16_t));
                if (fread(win + (win_size - FINE_STEP), sizeof(int16_t), FINE_STEP, in_fp) < FINE_STEP) {
                    break;
                }
                double cur_val = goertzel_norm(win, SYMBOL_SAMPLES, FREQ_SYNC) +
                                 goertzel_norm(win + SYMBOL_SAMPLES, SYMBOL_SAMPLES, FREQ_SYNC);
                if (cur_val >= best_val) {
                    best_val = cur_val;
                } else {
                    break; /* On vient de passer le sommet exact du SYNC-SYNC */
                }
            }

            fprintf(stderr, "[+] Synchronisation verrouillée ! Décodage...\n");

            size_t payload_cap = 64;
            size_t payload_len = 0;
            uint8_t *payload = malloc(payload_cap);
            if (!payload) {
                perror("malloc payload échoué");
                break;
            }

            bool frame_ended = false;
            int16_t sym_buf[SYMBOL_SAMPLES];

            /* 2. Lecture symbole par symbole (MSB first) */
            while (!frame_ended) {
                uint8_t byte_val = 0;
                for (int b = 7; b >= 0; b--) {
                    if (fread(sym_buf, sizeof(int16_t), SYMBOL_SAMPLES, in_fp) < SYMBOL_SAMPLES) {
                        frame_ended = true;
                        break;
                    }

                    double e0 = goertzel_norm(sym_buf, SYMBOL_SAMPLES, FREQ_BIT0);
                    double e1 = goertzel_norm(sym_buf, SYMBOL_SAMPLES, FREQ_BIT1);
                    double esync = goertzel_norm(sym_buf, SYMBOL_SAMPLES, FREQ_SYNC);

                    /* Détection du symbole de fin de trame SYNC */
                    if (esync > 0.30 && esync > 2.0 * (e0 + e1)) {
                        frame_ended = true;
                        break;
                    }

                    int bit = (e1 > e0) ? 1 : 0;
                    byte_val |= (uint8_t)(bit << b);
                }

                if (frame_ended) break;

                if (payload_len + 1 >= payload_cap) {
                    payload_cap *= 2;
                    uint8_t *new_p = realloc(payload, payload_cap);
                    if (!new_p) {
                        perror("realloc payload échoué");
                        free(payload);
                        payload = NULL;
                        break;
                    }
                    payload = new_p;
                }
                payload[payload_len++] = byte_val;
            }

            /* 3. Déchiffrement & vérification CRC-8 */
            if (payload && payload_len >= 2) {
                if (key && key[0] != '\0') {
                    xor_crypt(payload, payload_len, key);
                }

                size_t msg_len = payload_len - 1;
                uint8_t rx_crc = payload[msg_len];
                uint8_t calc_crc = compute_crc8(payload, msg_len);

                if (rx_crc == calc_crc) {
                    payload[msg_len] = '\0';
                    printf("\n[+] MESSAGE DÉCODÉ : %s\n\n", (char *)payload);
                    fflush(stdout);
                    valid_frames++;
                } else {
                    fprintf(stderr, "[-] Erreur CRC-8 (calculé 0x%02X != reçu 0x%02X)\n",
                            calc_crc, rx_crc);
                }
            }
            free(payload);

            /* 4. Rechargement de la fenêtre pour la trame suivante */
            if (fread(win, sizeof(int16_t), win_size, in_fp) < win_size) {
                break;
            }
        } else {
            /* Glissement normal de STEP échantillons */
            memmove(win, win + STEP, (win_size - STEP) * sizeof(int16_t));
            if (fread(win + (win_size - STEP), sizeof(int16_t), STEP, in_fp) < STEP) {
                break;
            }
        }
    }

    free(win);
    if (close_file) fclose(in_fp);
    return (valid_frames > 0) ? 0 : -1;
}