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

/* Analyse uniquement le cœur du symbole (ignore 15% au début/fin contre l'écho de la pièce) */
static double goertzel_core(const int16_t *samples, size_t n, double target_freq) {
    size_t margin = (n * 15) / 100;
    if (n <= margin * 2) {
        return goertzel_norm(samples, n, target_freq);
    }
    return goertzel_norm(samples + margin, n - (margin * 2), target_freq);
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

    /* Fenêtre glissante de 2 symboles (2 x SYMBOL_SAMPLES) */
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
    const size_t FINE_STEP = 20;  /* Pas de verrouillage précis (~0.45 ms) */
    int valid_frames = 0;

    while (1) {
        /* 1. Détection stricte du préambule SYNC-SYNC */
        double n1 = goertzel_core(win, SYMBOL_SAMPLES, FREQ_SYNC);
        double n2 = goertzel_core(win + SYMBOL_SAMPLES, SYMBOL_SAMPLES, FREQ_SYNC);
        double noise_b = goertzel_core(win, SYMBOL_SAMPLES, FREQ_BIT0) +
                         goertzel_core(win, SYMBOL_SAMPLES, FREQ_BIT1);

        /* Seuil strict pour ignorer le bruit de fond et les clics de démarrage */
        if (n1 > 0.22 && n2 > 0.22 && n1 > 3.0 * noise_b) {
            /* Recherche du maximum absolu sur une plage fixe d'un symbole */
            double best_val = n1 + n2;
            size_t best_offset = 0;
            size_t max_scan = SYMBOL_SAMPLES;

            size_t scan_buf_size = win_size + max_scan;
            int16_t *scan_buf = malloc(scan_buf_size * sizeof(int16_t));
            if (!scan_buf) break;

            memcpy(scan_buf, win, win_size * sizeof(int16_t));
            size_t extra_read = fread(scan_buf + win_size, sizeof(int16_t), max_scan, in_fp);
            size_t avail = win_size + extra_read;

            for (size_t off = FINE_STEP; off + win_size <= avail; off += FINE_STEP) {
                double val = goertzel_core(scan_buf + off, SYMBOL_SAMPLES, FREQ_SYNC) +
                             goertzel_core(scan_buf + off + SYMBOL_SAMPLES, SYMBOL_SAMPLES, FREQ_SYNC);
                if (val > best_val) {
                    best_val = val;
                    best_offset = off;
                }
            }

            size_t data_start = best_offset + win_size;

            fprintf(stderr, "[+] Synchronisation verrouillée (score=%.2f) ! Décodage...\n", best_val);

            size_t payload_cap = 64;
            size_t payload_len = 0;
            uint8_t *payload = malloc(payload_cap);
            if (!payload) {
                free(scan_buf);
                break;
            }

            bool frame_ended = false;
            int16_t sym_buf[SYMBOL_SAMPLES];
            size_t cursor = data_start;

            /* 2. Lecture symbole par symbole avec limite de sécurité (max 30 octets) */
            while (!frame_ended && payload_len < 30) {
                uint8_t byte_val = 0;
                for (int b = 7; b >= 0; b--) {
                    size_t copied = 0;
                    if (cursor < avail) {
                        size_t chunk = avail - cursor;
                        if (chunk > SYMBOL_SAMPLES) chunk = SYMBOL_SAMPLES;
                        memcpy(sym_buf, scan_buf + cursor, chunk * sizeof(int16_t));
                        cursor += chunk;
                        copied = chunk;
                    }
                    if (copied < SYMBOL_SAMPLES) {
                        size_t need = SYMBOL_SAMPLES - copied;
                        if (fread(sym_buf + copied, sizeof(int16_t), need, in_fp) < need) {
                            frame_ended = true;
                            break;
                        }
                    }

                    double e0 = goertzel_core(sym_buf, SYMBOL_SAMPLES, FREQ_BIT0);
                    double e1 = goertzel_core(sym_buf, SYMBOL_SAMPLES, FREQ_BIT1);
                    double esync = goertzel_core(sym_buf, SYMBOL_SAMPLES, FREQ_SYNC);

                    /* Fin de trame nette */
                    if (esync > 0.15 && esync > (e0 + e1)) {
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
                        free(payload);
                        payload = NULL;
                        break;
                    }
                    payload = new_p;
                }
                payload[payload_len++] = byte_val;
            }

            free(scan_buf);

            /* 3. Déchiffrement & affichage (Mode Troubleshooting : affiché même si CRC faux) */
            if (payload && payload_len >= 2) {
                if (key && key[0] != '\0') {
                    xor_crypt(payload, payload_len, key);
                }

                size_t msg_len = payload_len - 1;
                uint8_t rx_crc = payload[msg_len];
                uint8_t calc_crc = compute_crc8(payload, msg_len);

                payload[msg_len] = '\0'; /* Null-terminate pour affichage texte */

                if (rx_crc == calc_crc) {
                    printf("[+] MESSAGE DÉCODÉ (CRC Valide) : %s\n", (char *)payload);
                    valid_frames++;
                } else {
                    fprintf(stderr, "[-] Erreur CRC-8 (calculé 0x%02X != reçu 0x%02X)\n",
                            calc_crc, rx_crc);
                    printf("[!] MESSAGE BRUT (Erreur CRC)   : %s\n", (char *)payload);
                }
                fflush(stdout);
            }
            if (payload) free(payload);

            /* 4. Rechargement normal de la fenêtre pour la suite du flux */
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