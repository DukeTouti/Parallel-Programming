#ifndef RSA_CUDA_CUH
#define RSA_CUDA_CUH

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "arithmetique.cuh"

/* Verification systematique des appels a l'API CUDA (fichier, ligne et message en cas d'erreur) */
#define VERIFIER_CUDA(appel) \
	do { \
		cudaError_t erreur_cuda = (appel); \
		if (cudaSuccess != erreur_cuda) { \
			fprintf(stderr, "Erreur CUDA %s:%d : %s\n", __FILE__, __LINE__, cudaGetErrorString(erreur_cuda)); \
			exit(EXIT_FAILURE); \
		} \
	} while (0)

#define LARGEUR_LIGNE 1024 // nombre d'impairs par ligne de la table

/* Methodes de calcul de la phase premiers */
#define METHODE_NOMBRE 0 // un thread par impair : il fait seul toutes les divisions
#define METHODE_WARP 1   // un warp par impair : les 32 threads se partagent les diviseurs

#define TAILLE_WARP 32
#define MASQUE_WARP 0xffffffffu
#define THREADS_DEFAUT 256

/* Temps d'une execution GPU (en secondes) */
typedef struct {
	double t_transfert;     // copies hote <-> GPU (comprises dans les phases)
	double t_premiers;      // noyau de primalite, rapatriement de la table, extraction
	double t_cles;          // tirage de p et q, r, s (sur l'hote)
	double t_chiffrement;   // envoi du texte, C = B^r mod m sur le GPU, rapatriement
	double t_dechiffrement; // envoi des blocs chiffres, B = C^s mod m sur le GPU, rapatriement
	double t_total;         // somme des quatre phases
} temps_cuda_t;

/*Affiche le nom du GPU, sa capacite de calcul et sa memoire globale*/
void afficher_infos_gpu(void);

/*Algorithme complet. Phase premiers sur le GPU ("methode" : METHODE_NOMBRE ou METHODE_WARP,
  "threads" threads par bloc, multiple de 32), extraction des premiers et cles sur l'hote,
  chiffrement et dechiffrement sur le GPU (un thread par bloc de k caracteres).
  *cle recoit la cle, *premiers les premiers trouves, *chiffre les blocs chiffres et
  *dechiffre le texte dechiffre (alloues, a liberer). Renvoie le nombre de premiers,
  ou -1 si la cle ne peut pas etre generee.*/
int rsa_cuda(uint32_t premier_impair, int nb_lignes, const char *texte, int n, int methode, int threads,
	cle_rsa_t *cle, uint32_t **premiers, uint64_t **chiffre, char **dechiffre, temps_cuda_t *temps);

#endif /* RSA_CUDA_CUH */
