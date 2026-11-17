#ifndef AUDIO_H
#define AUDIO_H

#include <stddef.h>
#include <stdint.h>

#define SAMPLE_RATE    44100
#define SYMBOL_MS      60
#define SYMBOL_SAMPLES ((SAMPLE_RATE * SYMBOL_MS) / 1000)
#define FADE_MS        5
#define FADE_SAMPLES   ((SAMPLE_RATE * FADE_MS) / 1000)

#define FREQ_BIT0      15500.0
#define FREQ_BIT1      16200.0
#define FREQ_SYNC      16900.0
#define AMPLITUDE      28000.0
#define PI     3.14159265358979323846

/* Header WAV Standard PCM 16-bit Mono 44100 Hz (44 octets) */
#pragma pack(push, 1)
typedef struct {
    char     riff_tag[4];     /* "RIFF" */
    uint32_t riff_size;       /* Taille fichier - 8 */
    char     wave_tag[4];     /* "WAVE" */
    char     fmt_tag[4];      /* "fmt " */
    uint32_t fmt_size;        /* 16 pour PCM */
    uint16_t audio_format;    /* 1 pour PCM */
    uint16_t num_channels;    /* 1 Mono */
    uint32_t sample_rate;     /* 44100 */
    uint32_t byte_rate;       /* 44100 * 1 * 2 = 88200 */
    uint16_t block_align;     /* 2 */
    uint16_t bits_per_sample; /* 16 */
    char     data_tag[4];     /* "data" */
    uint32_t data_size;       /* NumSamples * 2 */
} wav_header_t;
#pragma pack(pop)

/* Calculs d'énergie Goertzel */
double goertzel_energy(const int16_t *samples, size_t n, double target_freq);
double goertzel_norm(const int16_t *samples, size_t n, double target_freq);

/* API Encodage et Décodage (input_filename == NULL => lecture depuis stdin) */
int encode_message(const char *message, const char *output_filename, const char *key);
int decode_audio(const char *input_filename, const char *key);

/* Utilitaires : CRC-8 et Chiffrement XOR */
uint8_t compute_crc8(const uint8_t *data, size_t len);
void xor_crypt(uint8_t *data, size_t len, const char *key);

#endif /* AUDIO_H */