#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "jeu_de_test.h"

int main(void) {
	uint64_t bornes[] = {100000, 1000000, 10000000, 100000000, 1000000000, 4000000000ULL};
	int tailles[] = {10, 1000, 100000, 1000000, 4000000, 16000000};
	int nb_bornes = sizeof(bornes) / sizeof(bornes[0]);
	int nb_tailles = sizeof(tailles) / sizeof(tailles[0]);
	int nb_tests = 0;
	int nb_echecs = 0;
	FILE *csv;
	int b, t;

	setvbuf(stdout, NULL, _IONBF, 0);

	/* ---------- Exemples du sujet ---------- */
	tester_exemples_sujet(&nb_tests, &nb_echecs);

	csv = ouvrir_csv();
	if (NULL == csv) {
		return 1;
	}

	/* ---------- Serie 1 : generation des premiers, borne croissante ---------- */
	printf("\n=== Serie premiers : table de %d x %d impairs, message de %d caracteres, %d repetitions par mesure ===\n",
		NB_LIGNES_PREMIERS, LARGEUR_LIGNE, TAILLE_PREMIERS, NB_REPETITIONS);

	for (b = 0; b < nb_bornes; b++) {
		tester_configuration(SERIE_PREMIERS, bornes[b], NB_LIGNES_PREMIERS, TAILLE_PREMIERS, csv, &nb_tests, &nb_echecs);
	}

	/* ---------- Serie 2 : chiffrement et dechiffrement, message croissant ---------- */
	printf("\n=== Serie chiffrement : borne %llu, table de %d x %d impairs, %d repetitions par mesure ===\n",
		BORNE_CHIFFREMENT, NB_LIGNES_CHIFFREMENT, LARGEUR_LIGNE, NB_REPETITIONS);

	for (t = 0; t < nb_tailles; t++) {
		tester_configuration(SERIE_CHIFFREMENT, BORNE_CHIFFREMENT, NB_LIGNES_CHIFFREMENT, tailles[t], csv, &nb_tests, &nb_echecs);
	}

	fclose(csv);

	printf("\n=== Bilan : %d / %d tests reussis | resultats dans %s ===\n", nb_tests - nb_echecs, nb_tests, FICHIER_CSV);
	return (0 == nb_echecs) ? 0 : 1;
}
