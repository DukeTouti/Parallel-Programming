#ifndef SEQUENTIEL_H
#define SEQUENTIEL_H

#include <stddef.h>
#include <stdint.h>

/* Memes constantes que MPI/arithmetique.h et CUDA/arithmetique.cuh */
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

/* ---------- Arithmetique ---------- */

/*Algorithme d'Euclide : pgcd(a, b)*/
uint64_t pgcd(uint64_t a, uint64_t b);

/*Algorithme d'Euclide etendu : renvoie s tel que r * s mod phi = 1,
  ou 0 si r n'est pas inversible modulo phi*/
uint64_t inverse_modulaire(uint64_t r, uint64_t phi);

/*(a * b) mod m sans debordement (produit sur 128 bits)*/
uint64_t mul_modulaire(uint64_t a, uint64_t b, uint64_t m);

/*a^y mod m par exponentiation rapide (Expmod du sujet, diviser pour regner)*/
uint64_t exp_modulaire(uint64_t a, uint64_t y, uint64_t m);

/*Test de primalite par divisions successives jusqu'a racine(n) (exercice 3 du sujet).
  Renvoie 1 si n est premier, 0 sinon.*/
int est_premier(uint32_t n);

/* ---------- Table des impairs et cles ---------- */

/*Premier impair de la table (borne si elle est impaire, borne + 1 sinon). Renvoie 0 si
  la table de nb_nombres impairs depasse 2^32 - 1 (m = p * q doit tenir sur 64 bits).*/
uint32_t premier_impair_table(uint64_t borne, int nb_nombres);

/*Phase "premiers" : teste les nb_nombres impairs premier_impair, premier_impair + 2, ...
  et range les premiers trouves (ordre croissant) dans premiers. Renvoie leur nombre.*/
int chercher_premiers(uint32_t premier_impair, int nb_nombres, uint32_t *premiers);

/*Nombre de caracteres par bloc : plus grand k tel que 256^k <= m (chaque bloc B < m)*/
int taille_bloc(uint64_t m);

/*Phase "cles" : tire p et q distincts dans premiers (srand(GRAINE_CLES)), calcule m, phi,
  r (premier impair >= R_INITIAL tel que pgcd(r, phi) = 1) et s = r^-1 mod phi.
  Renvoie 1 si la cle est valide, 0 sinon (moins de deux premiers, r ou s introuvable).*/
int generer_cles(const uint32_t *premiers, int nb_premiers, cle_rsa_t *cle);

/* ---------- Blocs, chiffrement et dechiffrement ---------- */

/*Code nb_caracteres caracteres (<= k) en un entier B < 256^k, en base 256, poids fort
  en tete ; un bloc incomplet (fin du message) est complete par des zeros*/
uint64_t empaqueter_bloc(const char *texte, int nb_caracteres, int k);

/*Operation inverse : ecrit les nb_caracteres premiers caracteres du bloc dans texte*/
void depaqueter_bloc(uint64_t bloc, char *texte, int nb_caracteres, int k);

/*Phase "chiffrement" : decoupe texte (n caracteres) en ceil(n / k) blocs B et calcule
  C = B^r mod m pour chacun*/
void chiffrer_message(const char *texte, int n, const cle_rsa_t *cle, uint64_t *chiffre);

/*Phase "dechiffrement" : B = C^s mod m pour chaque bloc, puis reconstitution des
  n caracteres du texte*/
void dechiffrer_message(const uint64_t *chiffre, int n, const cle_rsa_t *cle, char *texte);

/* ---------- Verification ---------- */

/*Empreinte FNV-1a sur 64 bits de "taille" octets (comparaison sans tout afficher)*/
uint64_t empreinte(const void *donnees, size_t taille);

#endif /* SEQUENTIEL_H */
