#!/usr/bin/env python3
"""
Lit resultats.csv (genere par le jeu de test) et trace :
  1. serie premiers : temps de la phase premiers vs borne (sequentiel, MPI pour chaque P, CUDA pour chaque methode)
  2. serie premiers : acceleration de la phase premiers vs borne
  3. serie chiffrement : temps chiffrement + dechiffrement vs taille du message
  4. serie chiffrement : acceleration chiffrement + dechiffrement vs taille du message
  5. MPI : acceleration de la phase etudiee vs nombre de processus, une courbe par serie (plus grande configuration)
  6. decomposition du temps (premiers, cles, chiffrement, dechiffrement) pour la plus grande configuration de chaque serie
Les graphes sont enregistres dans le repertoire graphes/.
"""

import csv
import os
from collections import defaultdict

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

CSV_PATH = "resultats.csv"
OUT_DIR = "graphes"


def charger_resultats(chemin):
	lignes = []
	with open(chemin, newline="") as f:
		lecteur = csv.DictReader(f)
		for ligne in lecteur:
			lignes.append({
				"serie": ligne["serie"],
				"version": ligne["version"],
				"configuration": ligne["configuration"],
				"nom": ligne["version"] + " " + ligne["configuration"],
				"borne": int(ligne["borne"]),
				"taille": int(ligne["taille"]),
				"nb_processus": int(ligne["nb_processus"]),
				"t_seq": float(ligne["t_seq"]),
				"t_seq_phase": float(ligne["t_seq_phase"]),
				"t_communication": float(ligne["t_communication"]),
				"t_premiers": float(ligne["t_premiers"]),
				"t_cles": float(ligne["t_cles"]),
				"t_chiffrement": float(ligne["t_chiffrement"]),
				"t_dechiffrement": float(ligne["t_dechiffrement"]),
				"t_total": float(ligne["t_total"]),
				"acceleration": float(ligne["acceleration"]),
				"acceleration_phase": float(ligne["acceleration_phase"]),
				"correct": int(ligne["correct"]),
			})
	return lignes


def sauver(nom):
	chemin = os.path.join(OUT_DIR, nom)
	plt.tight_layout()
	plt.savefig(chemin, dpi=150)
	plt.close()
	print(f"Enregistre : {chemin}")


def parametre_serie(serie):
	"""Grandeur qui varie dans la serie (axe des abscisses)"""
	if serie == "premiers":
		return "borne", "Borne de depart de la table des impairs"
	return "taille", "Taille du message (caracteres)"


def temps_phase(l):
	"""Temps de la phase etudiee par la serie, comme t_seq_phase dans le CSV"""
	if l["serie"] == "premiers":
		return l["t_premiers"]
	return l["t_chiffrement"] + l["t_dechiffrement"]


def tracer_temps(lignes, serie, titre, nom_fichier):
	cle_x, libelle_x = parametre_serie(serie)
	par_config = defaultdict(list)
	seq = {}
	for l in lignes:
		if l["serie"] == serie:
			par_config[l["nom"]].append((l[cle_x], temps_phase(l)))
			seq[l[cle_x]] = l["t_seq_phase"]
	if not seq:
		return

	plt.figure(figsize=(9, 6))
	abscisses = sorted(seq)
	plt.plot(abscisses, [seq[x] for x in abscisses], "k--o", label="sequentiel")
	for nom in par_config:
		points = sorted(par_config[nom])
		plt.plot([p[0] for p in points], [p[1] for p in points], marker="o", label=nom)

	plt.xlabel(libelle_x)
	plt.ylabel("Temps (s)")
	plt.title(titre)
	plt.xscale("log")
	plt.yscale("log")
	plt.legend()
	plt.grid(True, which="both", linestyle="--", alpha=0.5)
	sauver(nom_fichier)


def tracer_acceleration(lignes, serie, titre, nom_fichier):
	cle_x, libelle_x = parametre_serie(serie)
	par_config = defaultdict(list)
	for l in lignes:
		if l["serie"] == serie:
			par_config[l["nom"]].append((l[cle_x], l["acceleration_phase"]))
	if not par_config:
		return

	plt.figure(figsize=(9, 6))
	for nom in par_config:
		points = sorted(par_config[nom])
		plt.plot([p[0] for p in points], [p[1] for p in points], marker="o", label=nom)

	plt.axhline(1.0, color="gray", linestyle="--", label="acceleration = 1")
	plt.xlabel(libelle_x)
	plt.ylabel("Acceleration (temps sequentiel / temps parallele)")
	plt.title(titre)
	plt.xscale("log")
	plt.yscale("log")
	plt.legend()
	plt.grid(True, which="both", linestyle="--", alpha=0.5)
	sauver(nom_fichier)


def tracer_acceleration_mpi_vs_nprocs(lignes):
	plt.figure(figsize=(9, 6))
	nprocs_max = 1
	for serie in ("premiers", "chiffrement"):
		cle_x, _ = parametre_serie(serie)
		points_mpi = [l for l in lignes if l["serie"] == serie and l["version"] == "MPI"]
		if not points_mpi:
			continue
		x_max = max(l[cle_x] for l in points_mpi)
		points = sorted((l["nb_processus"], l["acceleration_phase"]) for l in points_mpi if l[cle_x] == x_max)
		nprocs_max = max(nprocs_max, max(p for p, _ in points))
		plt.plot([p[0] for p in points], [p[1] for p in points], marker="o", label=f"{serie} ({cle_x} = {x_max})")

	plt.plot([1, nprocs_max], [1, nprocs_max], linestyle="--", color="gray", label="acceleration ideale")
	plt.xlabel("Nombre de processus MPI")
	plt.ylabel("Acceleration de la phase etudiee")
	plt.title("MPI : acceleration en fonction du nombre de processus")
	plt.legend()
	plt.grid(True, linestyle="--", alpha=0.5)
	sauver("acceleration_mpi_vs_nprocs.png")


def tracer_decomposition(lignes, serie):
	cle_x, _ = parametre_serie(serie)
	points = [l for l in lignes if l["serie"] == serie]
	if not points:
		return
	x_max = max(l[cle_x] for l in points)
	points = [l for l in points if l[cle_x] == x_max]
	noms = [l["nom"] for l in points]
	x = range(len(points))
	premiers = [l["t_premiers"] for l in points]
	cles = [l["t_cles"] for l in points]
	chiffrement = [l["t_chiffrement"] for l in points]
	dechiffrement = [l["t_dechiffrement"] for l in points]
	bas_cles = premiers
	bas_chiffrement = [a + b for a, b in zip(bas_cles, cles)]
	bas_dechiffrement = [a + b for a, b in zip(bas_chiffrement, chiffrement)]

	plt.figure(figsize=(9, 6))
	plt.bar(x, premiers, label="premiers")
	plt.bar(x, cles, bottom=bas_cles, label="cles")
	plt.bar(x, chiffrement, bottom=bas_chiffrement, label="chiffrement")
	plt.bar(x, dechiffrement, bottom=bas_dechiffrement, label="dechiffrement")
	plt.scatter(list(x), [l["t_communication"] for l in points], color="black", marker="_", s=400, zorder=3,
		label="communication (MPI) / transferts (CUDA)")
	plt.xticks(list(x), noms, rotation=20)
	plt.ylabel("Temps (s)")
	plt.title(f"Decomposition du temps, serie {serie} ({cle_x} = {x_max})")
	plt.legend()
	plt.grid(True, axis="y", linestyle="--", alpha=0.5)
	sauver(f"decomposition_{serie}.png")


def main():
	if not os.path.exists(CSV_PATH):
		print(f"Fichier {CSV_PATH} introuvable. Lance d'abord ./jeu_de_test (ou make run).")
		return

	os.makedirs(OUT_DIR, exist_ok=True)

	lignes = charger_resultats(CSV_PATH)
	if not lignes:
		print(f"{CSV_PATH} est vide.")
		return

	tracer_temps(lignes, "premiers", "RSA : generation des nombres premiers en fonction de la borne", "temps_premiers_vs_borne.png")
	tracer_acceleration(lignes, "premiers", "RSA : acceleration de la generation des premiers", "acceleration_premiers_vs_borne.png")
	tracer_temps(lignes, "chiffrement", "RSA : chiffrement + dechiffrement en fonction de la taille du message", "temps_chiffrement_vs_taille.png")
	tracer_acceleration(lignes, "chiffrement", "RSA : acceleration du chiffrement + dechiffrement", "acceleration_chiffrement_vs_taille.png")
	tracer_acceleration_mpi_vs_nprocs(lignes)
	tracer_decomposition(lignes, "premiers")
	tracer_decomposition(lignes, "chiffrement")


if __name__ == "__main__":
	main()
