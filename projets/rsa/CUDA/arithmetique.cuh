#ifndef ARITHMETIQUE_CUH
#define ARITHMETIQUE_CUH

#include <stdint.h>

#define BORNE_MIN 10000 // pseudo-code du sujet : la valeur saisie doit etre > 10000
#define R_INITIAL 65537 // premier exposant de chiffrement essaye (puis r += 2)
#define GRAINE_CLES 2026 // graine du tirage aleatoire de p et q dans la table

/* Nombre de blocs de k caracteres necessaires pour n caracteres (dernier bloc incomplet) */
#define NB_BLOCS(n, k) (((n) + (k) - 1) / (k))

/* min(a, b) */
#define MINIMUM(a, b) (((a) <= (b)) ? (a) : (b))

/* Cle RSA : (m, r) cle publique, (m, s) cle privee */
typedef struct {
	uint32_t p;
	uint32_t q;
	uint64_t m;   // module de chiffrement m = p * q
	uint64_t phi; // indicatrice d'Euler phi(m) = (p - 1) * (q - 1)
	uint64_t r;   // exposant de chiffrement, pgcd(r, phi) = 1
	uint64_t s;   // exposant de dechiffrement, r * s mod phi = 1
	int k;        // nombre de caracteres par bloc (256^k <= m)
} cle_rsa_t;

/* ---------- Fonctions communes a l'hote et au GPU (definies ici pour etre inlinees dans les noyaux) ---------- */

/*(a * b) mod m sans debordement : m < 2^64, le produit tient sur 128 bits
  (unsigned __int128 est accepte dans le code GPU depuis CUDA 11.5)*/
static __host__ __device__ inline uint64_t mul_modulaire(uint64_t a, uint64_t b, uint64_t m) {
	return (uint64_t)(((unsigned __int128)a * b) % m);
}

/*Version iterative de Expmod : a^y = (a^2)^(y/2) si y est pair, a * (a^2)^((y-1)/2) sinon.
  On parcourt les bits de y du poids faible au poids fort : log2(y) iterations, au plus
  2 multiplications modulaires chacune.*/
static __host__ __device__ inline uint64_t exp_modulaire(uint64_t a, uint64_t y, uint64_t m) {
	uint64_t resultat = 1 % m;

	a %= m;

	while (y > 0) {
		if (y & 1) {
			resultat = mul_modulaire(resultat, a, m);
		}
		a = mul_modulaire(a, a, m);
		y >>= 1;
	}

	return resultat;
}

/*Test de primalite par divisions successives jusqu'a racine(n) (exercice 3 du sujet) :
  divisions par 2 puis par les impairs i tant que i <= n / i. Renvoie 1 si n est premier.*/
static __host__ __device__ inline int est_premier(uint32_t n) {
	uint32_t i;

	if (n < 2) {
		return 0;
	}
	if (2 == n) {
		return 1;
	}
	if (0 == n % 2) {
		return 0;
	}

	for (i = 3; i <= n / i; i += 2) {
		if (0 == n % i) {
			return 0;
		}
	}

	return 1;
}

/*Code nb_caracteres caracteres (<= k) en un entier B < 256^k, en base 256, poids fort
  en tete ; un bloc incomplet (fin du message) est complete par des zeros*/
static __host__ __device__ inline uint64_t empaqueter_bloc(const char *texte, int nb_caracteres, int k) {
	uint64_t bloc = 0;
	int i;

	for (i = 0; i < k; i++) {
		bloc <<= 8;
		if (i < nb_caracteres) {
			bloc |= (unsigned char)texte[i];
		}
	}

	return bloc;
}

/*Operation inverse : le caractere i est l'octet de poids 256^(k-1-i) du bloc*/
static __host__ __device__ inline void depaqueter_bloc(uint64_t bloc, char *texte, int nb_caracteres, int k) {
	int i;

	for (i = 0; i < nb_caracteres; i++) {
		texte[i] = (char)((bloc >> (8 * (k - 1 - i))) & 0xFF);
	}
}

/* ---------- Fonctions de l'hote (arithmetique.cu) ---------- */

/*Algorithme d'Euclide : pgcd(a, b)*/
uint64_t pgcd(uint64_t a, uint64_t b);

/*Algorithme d'Euclide etendu : renvoie s tel que r * s mod phi = 1,
  ou 0 si r n'est pas inversible modulo phi*/
uint64_t inverse_modulaire(uint64_t r, uint64_t phi);

/*Premier impair de la table (borne si elle est impaire, borne + 1 sinon). Renvoie 0 si
  la table de nb_nombres impairs depasse 2^32 - 1 (m = p * q doit tenir sur 64 bits).*/
uint32_t premier_impair_table(uint64_t borne, int nb_nombres);

/*Nombre de caracteres par bloc : plus grand k tel que 256^k <= m (chaque bloc B < m)*/
int taille_bloc(uint64_t m);

/*Tire p et q distincts dans premiers (srand(GRAINE_CLES)), calcule m, phi, r (premier
  impair >= R_INITIAL tel que pgcd(r, phi) = 1) et s = r^-1 mod phi.
  Renvoie 1 si la cle est valide, 0 sinon (moins de deux premiers, r ou s introuvable).*/
int generer_cles(const uint32_t *premiers, int nb_premiers, cle_rsa_t *cle);

#endif /* ARITHMETIQUE_CUH */
