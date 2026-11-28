#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <mpi.h>
#include "rsa_mpi.h"
#include "messages.h"

/* Usage : mpirun -np P ./rsa_mpi borne taille [nb_lignes] [csv]
   - borne     : les premiers sont cherches parmi les nb_lignes x LARGEUR_LIGNE impairs
                 a partir de borne (> 10000, comme dans le pseudo-code du sujet)
   - taille    : nombre de caracteres du message, genere aleatoirement
   - nb_lignes : nombre de lignes de la table des impairs (defaut : 128)
   - csv       : n'affiche qu'une ligne (pour le jeu de test) :
                 nb_premiers,p,q,m,r,s,t_communication,t_premiers,t_cles,t_chiffrement,
                 t_dechiffrement,t_total,empreinte_premiers,empreinte_chiffre,empreinte_dechiffre */

#define NB_LIGNES_DEFAUT 128
#define AFFICHAGE_MAX 64 // caracteres du message affiches
#define BLOCS_AFFICHES 6 // blocs chiffres affiches

int main(int argc, char *argv[]) {
	int rang, taille;
	char *texte = NULL;
	uint32_t *premiers = NULL;
	uint64_t *chiffre = NULL;
	char *dechiffre = NULL;
	uint64_t borne;
	uint32_t premier_impair = 0;
	int n, nb_lignes;
	int mode_csv;
	int ok = 1;
	int identique = 0;
	int nb_premiers;
	int nb_blocs;
	int b;
	cle_rsa_t cle;
	temps_mpi_t temps;

	MPI_Init(&argc, &argv);
	MPI_Comm_rank(MPI_COMM_WORLD, &rang);
	MPI_Comm_size(MPI_COMM_WORLD, &taille);

	if (argc < 3) {
		if (MAITRE == rang) {
			fprintf(stderr, "Usage : mpirun -np P %s borne taille [nb_lignes] [csv]\n", argv[0]);
		}
		MPI_Finalize();
		return 1;
	}

	borne = strtoull(argv[1], NULL, 10);
	n = atoi(argv[2]);
	nb_lignes = (argc > 3) ? atoi(argv[3]) : NB_LIGNES_DEFAUT;
	mode_csv = (argc > 4 && 0 == strcmp(argv[4], "csv"));

	/* ---------- Le maitre verifie les parametres et genere le message ---------- */
	if (MAITRE == rang) {
		if (borne <= BORNE_MIN) {
			fprintf(stderr, "Erreur : la borne doit etre superieure a %d\n", BORNE_MIN);
			ok = 0;
		} else if (n < 1 || nb_lignes < 1) {
			fprintf(stderr, "Erreur : taille et nb_lignes doivent etre positifs\n");
			ok = 0;
		} else {
			premier_impair = premier_impair_table(borne, nb_lignes * LARGEUR_LIGNE);
			if (0 == premier_impair) {
				fprintf(stderr, "Erreur : la table des impairs depasse 2^32 - 1 (m = p * q doit tenir sur 64 bits)\n");
				ok = 0;
			} else {
				texte = generer_message(n);
				ok = (NULL != texte);
			}
		}
	}
	MPI_Bcast(&ok, 1, MPI_INT, MAITRE, MPI_COMM_WORLD);
	if (!ok) {
		MPI_Finalize();
		return 1;
	}

	/* ---------- RSA : premiers, cles, chiffrement, dechiffrement ---------- */
	nb_premiers = rsa_mpi(premier_impair, nb_lignes, texte, n, MPI_COMM_WORLD, &cle, &premiers, &chiffre, &dechiffre, &temps);

	/* ---------- Affichage ---------- */
	if (MAITRE == rang && nb_premiers >= 0) {
		nb_blocs = NB_BLOCS(n, cle.k);
		identique = (0 == memcmp(texte, dechiffre, (size_t)n));

		if (mode_csv) {
			printf("%d,%" PRIu32 ",%" PRIu32 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%.9f,%.9f,%.9f,%.9f,%.9f,%.9f,%016" PRIx64 ",%016" PRIx64 ",%016" PRIx64 "\n",
				nb_premiers, cle.p, cle.q, cle.m, cle.r, cle.s,
				temps.t_communication, temps.t_premiers, temps.t_cles, temps.t_chiffrement, temps.t_dechiffrement, temps.t_total,
				empreinte(premiers, (size_t)nb_premiers * sizeof(uint32_t)),
				empreinte(chiffre, (size_t)nb_blocs * sizeof(uint64_t)),
				empreinte(dechiffre, (size_t)n));
		} else {
			printf("borne = %" PRIu64 " | %d processus | table de %d x %d impairs [%" PRIu32 " .. %" PRIu32 "] | message de %d caracteres\n",
				borne, taille, nb_lignes, LARGEUR_LIGNE, premier_impair,
				premier_impair + 2 * (uint32_t)(nb_lignes * LARGEUR_LIGNE - 1), n);
			printf("premiers trouves : %d (de %" PRIu32 " a %" PRIu32 ")\n", nb_premiers, premiers[0], premiers[nb_premiers - 1]);
			printf("p = %" PRIu32 " | q = %" PRIu32 " | phi(m) = %" PRIu64 " | %d caracteres par bloc\n", cle.p, cle.q, cle.phi, cle.k);
			printf("cle publique (m, r) = (%" PRIu64 ", %" PRIu64 ") | cle privee (m, s) = (%" PRIu64 ", %" PRIu64 ")\n",
				cle.m, cle.r, cle.m, cle.s);

			if (n <= AFFICHAGE_MAX) {
				printf("message   : %s\n", texte);
				printf("dechiffre : %s\n", dechiffre);
			} else {
				printf("message   : %.*s... (%d caracteres)\n", AFFICHAGE_MAX, texte, n);
				printf("dechiffre : %.*s... (%d caracteres)\n", AFFICHAGE_MAX, dechiffre, n);
			}
			printf("chiffre   :");
			for (b = 0; b < nb_blocs && b < BLOCS_AFFICHES; b++) {
				printf(" %" PRIu64, chiffre[b]);
			}
			printf("%s (%d blocs)\n", (nb_blocs > BLOCS_AFFICHES) ? " ..." : "", nb_blocs);

			printf("verification : texte dechiffre %s au message\n", identique ? "identique" : "DIFFERENT");
			printf("premiers = %.6f s | cles = %.6f s | chiffrement = %.6f s | dechiffrement = %.6f s | total = %.6f s (dont communication et attentes %.6f s)\n",
				temps.t_premiers, temps.t_cles, temps.t_chiffrement, temps.t_dechiffrement, temps.t_total, temps.t_communication);
		}
	}

	free(texte);
	free(premiers);
	free(chiffre);
	free(dechiffre);

	MPI_Finalize();
	if (MAITRE == rang) {
		return (nb_premiers >= 0 && identique) ? 0 : 1;
	}
	return (nb_premiers >= 0) ? 0 : 1;
}
