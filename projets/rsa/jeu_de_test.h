#ifndef JEU_DE_TEST_H
#define JEU_DE_TEST_H

#include <stdio.h>
#include <stdint.h>

/* Memes alphabet, graine et largeur de ligne que MPI/ et CUDA/ : le jeu de test regenere
   exactement le message et la table des impairs traites par les deux versions */
#define ALPHABET "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 "
#define GRAINE 42
#define LARGEUR_LIGNE 1024 // nombre d'impairs par ligne de la table

/* Nombre d'executions par configuration, on garde la mediane */
#define NB_REPETITIONS 3

#define FICHIER_CSV "resultats.csv"
#define EXEC_MPI "MPI/rsa_mpi"
#define EXEC_CUDA "CUDA/rsa_cuda"
#define MPIRUN "mpirun --oversubscribe"

/* Serie "premiers" : borne croissante, table de NB_LIGNES_PREMIERS lignes, petit message */
#define NB_LIGNES_PREMIERS 256
#define TAILLE_PREMIERS 10000

/* Serie "chiffrement" : message de taille croissante, borne fixe (m proche de 10^18) */
#define BORNE_CHIFFREMENT 1000000000ULL
#define NB_LIGNES_CHIFFREMENT 8

/* Series de mesures */
#define SERIE_PREMIERS 0    // phase mesuree : generation des nombres premiers
#define SERIE_CHIFFREMENT 1 // phases mesurees : chiffrement + dechiffrement

/* Resultat d'une execution MPI ou CUDA (lu sur sa sortie en mode csv) */
typedef struct {
	int nb_premiers;
	uint32_t p;
	uint32_t q;
	uint64_t m;
	uint64_t r;
	uint64_t s;
	double t_communication; // MPI : echanges et attentes | CUDA : transferts hote <-> GPU
	double t_premiers;
	double t_cles;
	double t_chiffrement;
	double t_dechiffrement;
	double t_total;
	uint64_t empreinte_premiers;
	uint64_t empreinte_chiffre;
	uint64_t empreinte_dechiffre;
} resultat_t;

/*Ouvre le CSV (ecrase) et ecrit la ligne d'en-tete. Renvoie NULL en cas d'erreur.*/
FILE *ouvrir_csv(void);

/*Verifie le code sequentiel sur les exemples numeriques du sujet (pgcd, Euclide etendu,
  Expmod, chiffrement de "HELLO" avec (m, r) = (1073, 71), dechiffrement avec s = 1079,
  primalite). Les compteurs de tests et d'echecs sont mis a jour.*/
void tester_exemples_sujet(int *nb_tests, int *nb_echecs);

/*Teste une configuration (borne, nb_lignes, taille du message) : regenere le message,
  calcule la reference sequentielle, execute MPI pour chaque nombre de processus et CUDA
  pour chaque methode, verifie chaque execution contre la reference, affiche une ligne
  par configuration et l'ajoute au CSV. "serie" : SERIE_PREMIERS ou SERIE_CHIFFREMENT.*/
void tester_configuration(int serie, uint64_t borne, int nb_lignes, int taille, FILE *csv,
	int *nb_tests, int *nb_echecs);

#endif /* JEU_DE_TEST_H */
