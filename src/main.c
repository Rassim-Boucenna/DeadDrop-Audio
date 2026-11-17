#include <stdio.h>
#include <string.h>
#include "audio.h"

static void print_usage(const char *prog_name)
{
    printf("DeadDrop-Audio CLI (Communication Acoustique Air-Gap)\n");
    printf("Utilisation :\n");
    printf("  %s encode \"<message>\" [out.wav] [--key <mot_de_passe>]\n", prog_name);
    printf("  %s decode [in.wav] [--key <mot_de_passe>]\n\n", prog_name);
    printf("Exemples :\n");
    printf("  %s encode \"Secret123\" secret.wav\n", prog_name);
    printf("  %s decode secret.wav --key monpass\n", prog_name);
    printf("  arecord -d 8 -f S16_LE -r 44100 -c 1 -t raw | %s decode -\n", prog_name);
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }

    const char *mode = argv[1];
    if (strcmp(mode, "-h") == 0 || strcmp(mode, "--help") == 0) {
        print_usage(argv[0]);
        return 0;
    }

    const char *key = NULL;
    const char *pos_args[2] = {NULL, NULL};
    int pos_count = 0;

    /* Séparation propre entre les options (--key) et les arguments positionnels */
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--key") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Erreur : L'option --key nécessite un mot de passe.\n");
                return 1;
            }
            key = argv[++i];
            if (key[0] == '\0') {
                fprintf(stderr, "Erreur : Le mot de passe après --key ne peut pas être vide.\n");
                return 1;
            }
        } else if (strncmp(argv[i], "--key=", 6) == 0) {
            key = argv[i] + 6;
            if (key[0] == '\0') {
                fprintf(stderr, "Erreur : Le mot de passe après --key= ne peut pas être vide.\n");
                return 1;
            }
        } else if (argv[i][0] == '-' && argv[i][1] != '\0') {
            /* Rejette les drapeaux inconnus, mais autorise "-" seul (pour stdin/stdout) */
            fprintf(stderr, "Erreur : Option inconnue '%s'.\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        } else {
            if (pos_count >= 2) {
                fprintf(stderr, "Erreur : Trop d'arguments fournis ('%s').\n", argv[i]);
                print_usage(argv[0]);
                return 1;
            }
            pos_args[pos_count++] = argv[i];
        }
    }

    if (strcmp(mode, "encode") == 0) {
        if (pos_count < 1) {
            fprintf(stderr, "Erreur : Message manquant à encoder.\n");
            print_usage(argv[0]);
            return 1;
        }
        const char *msg = pos_args[0];
        const char *outfile = (pos_count >= 2) ? pos_args[1] : "output.wav";
        return (encode_message(msg, outfile, key) == 0) ? 0 : 1;

    } else if (strcmp(mode, "decode") == 0) {
        if (pos_count > 1) {
            fprintf(stderr, "Erreur : Trop d'arguments pour le mode decode.\n");
            print_usage(argv[0]);
            return 1;
        }
        const char *infile = (pos_count == 1) ? pos_args[0] : "-";
        return (decode_audio(infile, key) == 0) ? 0 : 1;

    } else {
        fprintf(stderr, "Erreur : Mode inconnu '%s'.\n", mode);
        print_usage(argv[0]);
        return 1;
    }
}