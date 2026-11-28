#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "rsa_cuda.cuh"

/* ---------- Outils ---------- */

/*Renvoie un instant en secondes (horloge monotone)*/
static double chrono(void) {
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec * 1e-9;
}

/*Copie hote <-> GPU dont la duree est ajoutee a *t_transfert. Le GPU est d'abord
  synchronise : la mesure ne comprend pas la fin d'un noyau encore en cours.*/
static void copier(void *destination, const void *source, size_t taille, cudaMemcpyKind sens, double *t_transfert) {
	double debut;

	VERIFIER_CUDA(cudaDeviceSynchronize());
	debut = chrono();
	VERIFIER_CUDA(cudaMemcpy(destination, source, taille, sens));
	*t_transfert += chrono() - debut;
}

/* ---------- Informations sur le GPU ---------- */

void afficher_infos_gpu(void) {
	cudaDeviceProp proprietes;
	int peripherique;

	VERIFIER_CUDA(cudaGetDevice(&peripherique));
	VERIFIER_CUDA(cudaGetDeviceProperties(&proprietes, peripherique));

	printf("GPU : %s | capacite de calcul %d.%d | %d SM | memoire globale %.0f Mo\n",
		proprietes.name, proprietes.major, proprietes.minor, proprietes.multiProcessorCount,
		proprietes.totalGlobalMem / (1024.0 * 1024.0));
}

/* ---------- Phase premiers, methode 1 : un thread par impair ---------- */

/*Le thread i teste seul l'impair premier_impair + 2i. Les threads d'un warp avancent
  ensemble : un warp dure autant que son nombre le plus long a tester, c'est-a-dire
  presque toujours un nombre premier (racine(n) / 2 divisions), alors que la plupart des
  composes s'arretent des les premiers diviseurs (divergence).*/
__global__ void noyau_premiers_nombre(uint32_t *table, uint32_t premier_impair, int nb_nombres) {
	int i = blockIdx.x * blockDim.x + threadIdx.x;
	uint32_t valeur;

	if (i < nb_nombres) {
		valeur = premier_impair + 2 * (uint32_t)i;
		table[i] = est_premier(valeur) ? valeur : 0;
	}
}

/* ---------- Phase premiers, methode 2 : un warp par impair ---------- */

/*Les 32 threads d'un warp se partagent les diviseurs d'un meme impair : au tour t, le
  thread v teste le diviseur 3 + 2v + 64t. __any_sync rend a tout le warp le meme verdict
  (un diviseur trouve, ou plus aucun diviseur <= racine(n)) : le warp reste uniforme, sans
  divergence, et un premier ne coute plus que racine(n) / 64 tours au lieu de racine(n) / 2.
  Les impairs etant > 10000, les cas n < 9 n'ont pas besoin d'etre traites a part : un
  nombre sans diviseur teste est declare premier, comme dans est_premier.*/
__global__ void noyau_premiers_warp(uint32_t *table, uint32_t premier_impair, int nb_nombres) {
	size_t indice = ((size_t)blockIdx.x * blockDim.x + threadIdx.x) / TAILLE_WARP;
	uint32_t voie = threadIdx.x % TAILLE_WARP;
	uint32_t valeur, diviseur;
	int compose;

	if (indice < (size_t)nb_nombres) { // meme indice pour les 32 threads : test uniforme dans le warp
		valeur = premier_impair + 2 * (uint32_t)indice;
		compose = (valeur < 2) || (0 == valeur % 2 && 2 != valeur);
		diviseur = 3 + 2 * voie;

		while (!compose && __any_sync(MASQUE_WARP, diviseur <= valeur / diviseur)) {
			compose = __any_sync(MASQUE_WARP, diviseur <= valeur / diviseur && 0 == valeur % diviseur);
			diviseur += 2 * TAILLE_WARP;
		}

		if (0 == voie) {
			table[indice] = compose ? 0 : valeur;
		}
	}
}

/* ---------- Phases chiffrement et dechiffrement : un thread par bloc ---------- */

/*Le thread b empaquete les caracteres [b * k, b * k + k[ et calcule C = B^r mod m*/
__global__ void noyau_chiffrer(const char *texte, int n, int k, uint64_t m, uint64_t r, uint64_t *chiffre) {
	int b = blockIdx.x * blockDim.x + threadIdx.x;
	int debut;

	if (b < NB_BLOCS(n, k)) {
		debut = b * k;
		chiffre[b] = exp_modulaire(empaqueter_bloc(&texte[debut], MINIMUM(k, n - debut), k), r, m);
	}
}

/*Le thread b calcule B = C^s mod m et ecrit les caracteres [b * k, b * k + k[*/
__global__ void noyau_dechiffrer(const uint64_t *chiffre, int n, int k, uint64_t m, uint64_t s, char *texte) {
	int b = blockIdx.x * blockDim.x + threadIdx.x;
	int debut;

	if (b < NB_BLOCS(n, k)) {
		debut = b * k;
		depaqueter_bloc(exp_modulaire(chiffre[b], s, m), &texte[debut], MINIMUM(k, n - debut), k);
	}
}

/* ---------- Algorithme complet ---------- */

/*Allocations (hors mesure), puis les quatre phases. Chaque phase part de donnees sur
  l'hote et y rend son resultat (la table, les blocs chiffres, le texte dechiffre) :
  les transferts font partie du cout, comme les communications en MPI.*/
int rsa_cuda(uint32_t premier_impair, int nb_lignes, const char *texte, int n, int methode, int threads,
	cle_rsa_t *cle, uint32_t **premiers, uint64_t **chiffre, char **dechiffre, temps_cuda_t *temps) {
	int nb_nombres = nb_lignes * LARGEUR_LIGNE;
	uint32_t *table = (uint32_t *)malloc((size_t)nb_nombres * sizeof(uint32_t));
	uint32_t *dTable = NULL;
	char *dTexte = NULL;
	uint64_t *dChiffre = NULL;
	int nb_premiers = 0;
	int nb_blocs, nb_blocs_grille;
	int i;
	double t0, t1, t2, t3, t4;

	/* ---------- Allocations (k >= 1 : au plus n blocs) ---------- */
	*chiffre = (uint64_t *)malloc((size_t)n * sizeof(uint64_t));
	*dechiffre = (char *)malloc((size_t)n + 1);
	if (NULL == table || NULL == *chiffre || NULL == *dechiffre) {
		fprintf(stderr, "Erreur : allocation impossible sur l'hote (n = %d, %d lignes)\n", n, nb_lignes);
		free(table);
		return -1;
	}
	VERIFIER_CUDA(cudaMalloc((void **)&dTable, (size_t)nb_nombres * sizeof(uint32_t)));
	VERIFIER_CUDA(cudaMalloc((void **)&dTexte, (size_t)n));
	VERIFIER_CUDA(cudaMalloc((void **)&dChiffre, (size_t)n * sizeof(uint64_t)));

	temps->t_transfert = 0.0;
	t0 = chrono();

	/* ---------- Phase 1 : primalite de chaque impair sur le GPU ---------- */
	if (METHODE_WARP == methode) {
		nb_blocs_grille = (int)(((size_t)nb_nombres * TAILLE_WARP + threads - 1) / threads);
		noyau_premiers_warp<<<nb_blocs_grille, threads>>>(dTable, premier_impair, nb_nombres);
	} else {
		nb_blocs_grille = (nb_nombres + threads - 1) / threads;
		noyau_premiers_nombre<<<nb_blocs_grille, threads>>>(dTable, premier_impair, nb_nombres);
	}
	VERIFIER_CUDA(cudaGetLastError());
	copier(table, dTable, (size_t)nb_nombres * sizeof(uint32_t), cudaMemcpyDeviceToHost, &temps->t_transfert);

	for (i = 0; i < nb_nombres; i++) { // extraction sur place, ordre croissant conserve
		if (0 != table[i]) {
			table[nb_premiers] = table[i];
			nb_premiers++;
		}
	}

	t1 = chrono();

	/* ---------- Phase 2 : cles sur l'hote (calcul sequentiel, negligeable) ---------- */
	if (!generer_cles(table, nb_premiers, cle)) {
		fprintf(stderr, "Erreur : generation de la cle impossible (%d premiers trouves)\n", nb_premiers);
		free(table);
		VERIFIER_CUDA(cudaFree(dTable));
		VERIFIER_CUDA(cudaFree(dTexte));
		VERIFIER_CUDA(cudaFree(dChiffre));
		return -1;
	}
	nb_blocs = NB_BLOCS(n, cle->k);
	nb_blocs_grille = (nb_blocs + threads - 1) / threads;

	t2 = chrono();

	/* ---------- Phase 3 : chiffrement sur le GPU ---------- */
	copier(dTexte, texte, (size_t)n, cudaMemcpyHostToDevice, &temps->t_transfert);
	noyau_chiffrer<<<nb_blocs_grille, threads>>>(dTexte, n, cle->k, cle->m, cle->r, dChiffre);
	VERIFIER_CUDA(cudaGetLastError());
	copier(*chiffre, dChiffre, (size_t)nb_blocs * sizeof(uint64_t), cudaMemcpyDeviceToHost, &temps->t_transfert);

	t3 = chrono();

	/* ---------- Phase 4 : dechiffrement sur le GPU (a partir des blocs recus) ---------- */
	copier(dChiffre, *chiffre, (size_t)nb_blocs * sizeof(uint64_t), cudaMemcpyHostToDevice, &temps->t_transfert);
	noyau_dechiffrer<<<nb_blocs_grille, threads>>>(dChiffre, n, cle->k, cle->m, cle->s, dTexte);
	VERIFIER_CUDA(cudaGetLastError());
	copier(*dechiffre, dTexte, (size_t)n, cudaMemcpyDeviceToHost, &temps->t_transfert);
	(*dechiffre)[n] = '\0';

	t4 = chrono();

	temps->t_premiers = t1 - t0;
	temps->t_cles = t2 - t1;
	temps->t_chiffrement = t3 - t2;
	temps->t_dechiffrement = t4 - t3;
	temps->t_total = t4 - t0;

	*premiers = table; // les nb_premiers premieres cases de la table

	VERIFIER_CUDA(cudaFree(dTable));
	VERIFIER_CUDA(cudaFree(dTexte));
	VERIFIER_CUDA(cudaFree(dChiffre));

	return nb_premiers;
}
