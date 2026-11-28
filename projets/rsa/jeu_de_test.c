#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <time.h>
#include "jeu_de_test.h"
#include "sequentiel.h"

/* Configurations testees pour chaque taille */
static const int nprocs_a_tester[] = {1, 2, 4, 8};
static const char *methodes_cuda[] = {"nombre", "warp"};
static const int threads_cuda[] = {256, 256}; // threads par bloc

#define NB_NPROCS ((int)(sizeof(nprocs_a_tester) / sizeof(nprocs_a_tester[0])))
#define NB_METHODES_CUDA ((int)(sizeof(methodes_cuda) / sizeof(methodes_cuda[0])))

/* Temps de la reference sequentielle (medianes) */
typedef struct {
	double t_premiers;
	double t_cles;
	double t_chiffrement;
	double t_dechiffrement;
	double t_total;
} temps_seq_t;

/* Reference sequentielle a laquelle chaque execution est comparee */
typedef struct {
	int nb_premiers;
	cle_rsa_t cle;
	uint64_t empreinte_premiers;
	uint64_t empreinte_chiffre;
	uint64_t empreinte_message;
} reference_t;

/* ---------- Outils ---------- */

/*Renvoie un instant en secondes (horloge monotone)*/
static double chrono(void) {
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec * 1e-9;
}

/*Compare deux doubles pour qsort*/
static int comparer_doubles(const void *a, const void *b) {
	double da = *(const double *)a;
	double db = *(const double *)b;

	return (da > db) - (da < db);
}

/*Mediane d'un tableau de nb doubles (le tableau est trie)*/
static double mediane(double valeurs[], int nb) {
	qsort(valeurs, nb, sizeof(double), comparer_doubles);
	if (nb % 2 == 1) {
		return valeurs[nb / 2];
	}
	return (valeurs[nb / 2 - 1] + valeurs[nb / 2]) / 2.0;
}

/*Ouvre le CSV (ecrase) et ecrit la ligne d'en-tete*/
FILE *ouvrir_csv(void) {
	FILE *csv = fopen(FICHIER_CSV, "w");

	if (NULL == csv) {
		perror(FICHIER_CSV);
		return NULL;
	}

	fprintf(csv, "serie,version,configuration,borne,taille,nb_lignes,nb_processus,nb_premiers,t_seq,t_seq_phase,t_communication,t_premiers,t_cles,t_chiffrement,t_dechiffrement,t_total,acceleration,acceleration_phase,correct\n");
	return csv;
}

/* ---------- Exemples du sujet ---------- */

/*Affiche le resultat d'une verification et met a jour les compteurs*/
static void verifier_exemple(const char *description, int condition, int *nb_tests, int *nb_echecs) {
	printf("  %-70s %s\n", description, condition ? "OK" : "ECHEC");
	(*nb_tests)++;
	if (!condition) {
		(*nb_echecs)++;
	}
}

void tester_exemples_sujet(int *nb_tests, int *nb_echecs) {
	const uint64_t blocs_hello[] = {726, 976, 767, 900}; // "HELLO" = 72 69 76 76 79 -> 726 976 767 900
	const uint64_t chiffres_hello[] = {436, 822, 825, 552};
	const uint64_t blocs_bob[] = {10, 52, 215, 211, 901, 91, 305}; // "JEVOUSAIME"
	const uint64_t chiffres_bob[] = {755, 1324, 2823, 3550, 3763, 2237, 2052};
	char texte[8] = "RSA2026";
	char retrouve[8] = {0};
	uint64_t bloc;
	int ok;
	int i;

	printf("=== Exemples numeriques du sujet (code sequentiel) ===\n");

	/* ---------- Euclide ---------- */
	verifier_exemple("pgcd(1071, 1029) = 21", 21 == pgcd(1071, 1029), nb_tests, nb_echecs);
	verifier_exemple("pgcd(255, 141) = 3", 3 == pgcd(255, 141), nb_tests, nb_echecs);
	verifier_exemple("inverse de 4 modulo 9 = 7", 7 == inverse_modulaire(4, 9), nb_tests, nb_echecs);
	verifier_exemple("6 n'est pas inversible modulo 9", 0 == inverse_modulaire(6, 9), nb_tests, nb_echecs);
	verifier_exemple("1 = -209 * 4090 + 1887 * 453 : inverse de 453 modulo 4090 = 1887",
		1887 == inverse_modulaire(453, 4090), nb_tests, nb_echecs);
	verifier_exemple("m = 53 * 97, r = 7 : s = 4279", 4279 == inverse_modulaire(7, 52 * 96), nb_tests, nb_echecs);

	/* s = 1079 dans le sujet : 1079 = 71 + 1008, l'inverse reduit modulo phi est 71 */
	verifier_exemple("p = 29, q = 37, r = 71 : s = 1079 = 71 (mod 1008)",
		1079 % 1008 == inverse_modulaire(71, 28 * 36), nb_tests, nb_echecs);

	/* ---------- Expmod : chiffrement / dechiffrement des exemples ---------- */
	ok = 1;
	for (i = 0; i < 4; i++) {
		ok = ok && (chiffres_hello[i] == exp_modulaire(blocs_hello[i], 71, 1073));
	}
	verifier_exemple("HELLO : 726 976 767 900 -> 436 822 825 552 avec (1073, 71)", ok, nb_tests, nb_echecs);

	ok = 1;
	for (i = 0; i < 4; i++) {
		ok = ok && (blocs_hello[i] == exp_modulaire(chiffres_hello[i], 1079, 1073));
	}
	verifier_exemple("436 822 825 552 -> 726 976 767 900 avec (1073, 1079)", ok, nb_tests, nb_echecs);

	ok = 1;
	for (i = 0; i < 7; i++) {
		ok = ok && (chiffres_bob[i] == exp_modulaire(blocs_bob[i], 7, 5141))
			&& (blocs_bob[i] == exp_modulaire(chiffres_bob[i], 4279, 5141));
	}
	verifier_exemple("JEVOUSAIME : chiffrement (5141, 7) et dechiffrement (5141, 4279)", ok, nb_tests, nb_echecs);

	/* ---------- Primalite (exercice 3) ---------- */
	verifier_exemple("29, 37, 53, 97 et 2 sont premiers",
		est_premier(29) && est_premier(37) && est_premier(53) && est_premier(97) && est_premier(2), nb_tests, nb_echecs);
	verifier_exemple("1, 45, 60, 453 et 1073 ne sont pas premiers",
		!est_premier(1) && !est_premier(45) && !est_premier(60) && !est_premier(453) && !est_premier(1073), nb_tests, nb_echecs);
	verifier_exemple("4294967291 (plus grand premier < 2^32) est premier, 4294967295 non",
		est_premier(4294967291U) && !est_premier(4294967295U), nb_tests, nb_echecs);

	/* ---------- Blocs de k caracteres ---------- */
	bloc = empaqueter_bloc(texte, 7, 7);
	depaqueter_bloc(bloc, retrouve, 7, 7);
	verifier_exemple("empaqueter puis depaqueter \"RSA2026\" (k = 7)", 0 == strcmp(texte, retrouve), nb_tests, nb_echecs);
	verifier_exemple("taille_bloc(256) = 1, taille_bloc(16782193) = 3, taille_bloc(2^63) = 7",
		1 == taille_bloc(256) && 3 == taille_bloc(16782193ULL) && 7 == taille_bloc(1ULL << 63), nb_tests, nb_echecs);
}

/* ---------- Message ---------- */

/*Meme generation que MPI/messages.c et CUDA/messages.cu : srand(GRAINE) puis n tirages*/
static char *generer_message(int longueur) {
	char *texte = malloc((size_t)longueur + 1);
	int taille_alphabet = (int)strlen(ALPHABET);
	int i;

	if (NULL == texte) {
		return NULL;
	}

	srand(GRAINE);
	for (i = 0; i < longueur; i++) {
		texte[i] = ALPHABET[rand() % taille_alphabet];
	}
	texte[longueur] = '\0';

	return texte;
}

/* ---------- Reference sequentielle ---------- */

/*Execute NB_REPETITIONS fois les quatre phases sequentielles (code du sujet), garde la
  mediane de chaque temps et remplit la reference. Renvoie 1 si tout s'est bien passe.*/
static int calculer_reference(const char *texte, int n, uint32_t premier_impair, int nb_nombres,
	reference_t *ref, temps_seq_t *med) {
	double t_premiers[NB_REPETITIONS], t_cles[NB_REPETITIONS], t_chiffrement[NB_REPETITIONS], t_dechiffrement[NB_REPETITIONS], t_total[NB_REPETITIONS];
	uint32_t *premiers = malloc((size_t)nb_nombres * sizeof(uint32_t));
	uint64_t *chiffre = malloc((size_t)n * sizeof(uint64_t)); // k >= 1 : au plus n blocs
	char *dechiffre = malloc((size_t)n + 1);
	int ok = (NULL != premiers && NULL != chiffre && NULL != dechiffre);
	int rep;

	for (rep = 0; rep < NB_REPETITIONS && ok; rep++) {
		double t0, t1, t2, t3, t4;

		t0 = chrono();
		ref->nb_premiers = chercher_premiers(premier_impair, nb_nombres, premiers);
		t1 = chrono();
		ok = generer_cles(premiers, ref->nb_premiers, &ref->cle);
		t2 = chrono();
		if (ok) {
			chiffrer_message(texte, n, &ref->cle, chiffre);
			t3 = chrono();
			dechiffrer_message(chiffre, n, &ref->cle, dechiffre);
			t4 = chrono();

			t_premiers[rep] = t1 - t0;
			t_cles[rep] = t2 - t1;
			t_chiffrement[rep] = t3 - t2;
			t_dechiffrement[rep] = t4 - t3;
			t_total[rep] = t4 - t0;
		}
	}

	if (ok) {
		ok = (0 == memcmp(texte, dechiffre, (size_t)n)); // la reference elle-meme doit etre correcte
		ref->empreinte_premiers = empreinte(premiers, (size_t)ref->nb_premiers * sizeof(uint32_t));
		ref->empreinte_chiffre = empreinte(chiffre, (size_t)NB_BLOCS(n, ref->cle.k) * sizeof(uint64_t));
		ref->empreinte_message = empreinte(texte, (size_t)n);

		med->t_premiers = mediane(t_premiers, NB_REPETITIONS);
		med->t_cles = mediane(t_cles, NB_REPETITIONS);
		med->t_chiffrement = mediane(t_chiffrement, NB_REPETITIONS);
		med->t_dechiffrement = mediane(t_dechiffrement, NB_REPETITIONS);
		med->t_total = mediane(t_total, NB_REPETITIONS);
	}

	free(premiers);
	free(chiffre);
	free(dechiffre);
	return ok;
}

/* ---------- Executions ---------- */

/*Lance une commande (MPI ou CUDA en mode csv) et lit sa ligne de resultat :
  nb_premiers,p,q,m,r,s,t_communication,t_premiers,t_cles,t_chiffrement,t_dechiffrement,
  t_total,empreinte_premiers,empreinte_chiffre,empreinte_dechiffre
  Renvoie 1 si tout s'est bien passe.*/
static int executer(const char *commande, resultat_t *r) {
	FILE *sortie = popen(commande, "r");
	char *ligne = NULL;
	size_t taille_ligne = 0;
	ssize_t lus;
	int ok = 0;

	if (NULL == sortie) {
		perror(commande);
		return 0;
	}

	lus = getline(&ligne, &taille_ligne, sortie);
	if (lus > 0 && 15 == sscanf(ligne, "%d,%" SCNu32 ",%" SCNu32 ",%" SCNu64 ",%" SCNu64 ",%" SCNu64
			",%lf,%lf,%lf,%lf,%lf,%lf,%" SCNx64 ",%" SCNx64 ",%" SCNx64,
			&r->nb_premiers, &r->p, &r->q, &r->m, &r->r, &r->s,
			&r->t_communication, &r->t_premiers, &r->t_cles, &r->t_chiffrement, &r->t_dechiffrement, &r->t_total,
			&r->empreinte_premiers, &r->empreinte_chiffre, &r->empreinte_dechiffre)) {
		ok = 1;
	}

	free(ligne);
	if (0 != pclose(sortie)) {
		ok = 0;
	}
	if (!ok) {
		fprintf(stderr, "Echec de la commande : %s\n", commande);
	}
	return ok;
}

/*Execute NB_REPETITIONS fois la commande, garde la mediane de chaque temps et verifie la
  premiere execution contre la reference : memes premiers, memes cles, meme chiffre, et
  texte dechiffre identique au message. Renvoie 1 si correct.*/
static int executer_et_verifier(const char *commande, const reference_t *ref, resultat_t *med) {
	double t_communication[NB_REPETITIONS], t_premiers[NB_REPETITIONS], t_cles[NB_REPETITIONS];
	double t_chiffrement[NB_REPETITIONS], t_dechiffrement[NB_REPETITIONS], t_total[NB_REPETITIONS];
	int correct = 0;
	int rep;

	memset(med, 0, sizeof(*med)); // en cas d'echec, la ligne sortira en ECHEC avec des zeros

	for (rep = 0; rep < NB_REPETITIONS; rep++) {
		resultat_t r;

		if (!executer(commande, &r)) {
			return 0;
		}

		if (0 == rep) { // verification sur la premiere execution
			correct = (r.nb_premiers == ref->nb_premiers)
				&& (r.empreinte_premiers == ref->empreinte_premiers)
				&& (r.p == ref->cle.p) && (r.q == ref->cle.q) && (r.m == ref->cle.m)
				&& (r.r == ref->cle.r) && (r.s == ref->cle.s)
				&& (r.empreinte_chiffre == ref->empreinte_chiffre)
				&& (r.empreinte_dechiffre == ref->empreinte_message);
			*med = r;
		}

		t_communication[rep] = r.t_communication;
		t_premiers[rep] = r.t_premiers;
		t_cles[rep] = r.t_cles;
		t_chiffrement[rep] = r.t_chiffrement;
		t_dechiffrement[rep] = r.t_dechiffrement;
		t_total[rep] = r.t_total;
	}

	med->t_communication = mediane(t_communication, NB_REPETITIONS);
	med->t_premiers = mediane(t_premiers, NB_REPETITIONS);
	med->t_cles = mediane(t_cles, NB_REPETITIONS);
	med->t_chiffrement = mediane(t_chiffrement, NB_REPETITIONS);
	med->t_dechiffrement = mediane(t_dechiffrement, NB_REPETITIONS);
	med->t_total = mediane(t_total, NB_REPETITIONS);
	return correct;
}

/*Temps de la phase etudiee par la serie : premiers, ou chiffrement + dechiffrement*/
static double temps_phase(int serie, double t_premiers, double t_chiffrement, double t_dechiffrement) {
	if (SERIE_PREMIERS == serie) {
		return t_premiers;
	}
	return t_chiffrement + t_dechiffrement;
}

/*Affiche une ligne de resultat et l'ajoute au CSV*/
static void enregistrer(FILE *csv, int serie, const char *version, const char *configuration,
	uint64_t borne, int taille, int nb_lignes, int nprocs, const temps_seq_t *seq,
	const resultat_t *r, int correct) {
	double t_seq_phase = temps_phase(serie, seq->t_premiers, seq->t_chiffrement, seq->t_dechiffrement);
	double t_phase = temps_phase(serie, r->t_premiers, r->t_chiffrement, r->t_dechiffrement);
	double acceleration = (r->t_total > 0.0) ? seq->t_total / r->t_total : 0.0;
	double acceleration_phase = (t_phase > 0.0) ? t_seq_phase / t_phase : 0.0;

	printf("%-4s %-9s | seq = %9.5f s | par = %9.5f s (prem %.5f, cles %.5f, chif %.5f, dechif %.5f, comm %.5f) | acc = %6.2fx | acc phase = %6.2fx | %s\n",
		version, configuration, seq->t_total, r->t_total, r->t_premiers, r->t_cles, r->t_chiffrement,
		r->t_dechiffrement, r->t_communication, acceleration, acceleration_phase, correct ? "OK" : "ECHEC");

	if (NULL != csv) {
		fprintf(csv, "%s,%s,%s,%" PRIu64 ",%d,%d,%d,%d,%.9f,%.9f,%.9f,%.9f,%.9f,%.9f,%.9f,%.9f,%.6f,%.6f,%d\n",
			(SERIE_PREMIERS == serie) ? "premiers" : "chiffrement", version, configuration, borne, taille,
			nb_lignes, nprocs, r->nb_premiers, seq->t_total, t_seq_phase, r->t_communication, r->t_premiers,
			r->t_cles, r->t_chiffrement, r->t_dechiffrement, r->t_total, acceleration, acceleration_phase, correct);
		fflush(csv);
	}
}

/* ---------- Test d'une configuration ---------- */

void tester_configuration(int serie, uint64_t borne, int nb_lignes, int taille, FILE *csv,
	int *nb_tests, int *nb_echecs) {
	int nb_nombres = nb_lignes * LARGEUR_LIGNE;
	uint32_t premier_impair = premier_impair_table(borne, nb_nombres);
	char *texte;
	reference_t ref;
	temps_seq_t seq;
	char commande[256];
	char configuration[64];
	int p, c;

	if (0 == premier_impair) {
		fprintf(stderr, "Erreur : la table (borne = %" PRIu64 ", %d impairs) depasse 2^32\n", borne, nb_nombres);
		(*nb_tests)++;
		(*nb_echecs)++;
		return;
	}

	/* ---------- Meme message que MPI et CUDA ---------- */
	texte = generer_message(taille);
	if (NULL == texte) {
		fprintf(stderr, "Erreur : allocation du message impossible (taille = %d)\n", taille);
		return;
	}

	/* ---------- Reference sequentielle (code du sujet) ---------- */
	if (!calculer_reference(texte, taille, premier_impair, nb_nombres, &ref, &seq)) {
		fprintf(stderr, "Erreur : reference sequentielle impossible (borne = %" PRIu64 ", taille = %d)\n", borne, taille);
		(*nb_tests)++;
		(*nb_echecs)++;
		free(texte);
		return;
	}

	printf("\n=== %s | borne = %" PRIu64 " | %d impairs | %d premiers | message de %d caracteres ===\n",
		(SERIE_PREMIERS == serie) ? "premiers" : "chiffrement", borne, nb_nombres, ref.nb_premiers, taille);
	printf("    p = %" PRIu32 " | q = %" PRIu32 " | m = %" PRIu64 " | r = %" PRIu64 " | s = %" PRIu64 " | k = %d | sequentiel = %.5f s\n",
		ref.cle.p, ref.cle.q, ref.cle.m, ref.cle.r, ref.cle.s, ref.cle.k, seq.t_total);

	/* ---------- MPI : plusieurs nombres de processus ---------- */
	for (p = 0; p < NB_NPROCS; p++) {
		resultat_t r;
		int correct;

		snprintf(commande, sizeof(commande), "%s -np %d %s %" PRIu64 " %d %d csv",
			MPIRUN, nprocs_a_tester[p], EXEC_MPI, borne, taille, nb_lignes);
		snprintf(configuration, sizeof(configuration), "P=%d", nprocs_a_tester[p]);

		correct = executer_et_verifier(commande, &ref, &r);
		enregistrer(csv, serie, "MPI", configuration, borne, taille, nb_lignes, nprocs_a_tester[p], &seq, &r, correct);
		(*nb_tests)++;
		if (!correct) {
			(*nb_echecs)++;
		}
	}

	/* ---------- CUDA : plusieurs methodes ---------- */
	for (c = 0; c < NB_METHODES_CUDA; c++) {
		resultat_t r;
		int correct;

		snprintf(commande, sizeof(commande), "%s %" PRIu64 " %d %s %d %d csv",
			EXEC_CUDA, borne, taille, methodes_cuda[c], threads_cuda[c], nb_lignes);
		snprintf(configuration, sizeof(configuration), "%s %d", methodes_cuda[c], threads_cuda[c]);

		correct = executer_et_verifier(commande, &ref, &r);
		enregistrer(csv, serie, "CUDA", configuration, borne, taille, nb_lignes, 0, &seq, &r, correct);
		(*nb_tests)++;
		if (!correct) {
			(*nb_echecs)++;
		}
	}

	free(texte);
}
