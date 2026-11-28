# Makefile du Projet 2 - RSA (version MPI)

CC = mpicc
CFLAGS = -O2 -Wall -Wextra
MPIRUN = mpirun --oversubscribe
NP = 4
TARGET = rsa_mpi

SOURCES = main.c rsa_mpi.c arithmetique.c messages.c
HEADERS = rsa_mpi.h arithmetique.h messages.h
OBJECTS = $(SOURCES:.c=.o)

# Regle par defaut
all: $(TARGET)

# Creation de l'executable (les .o sont supprimes aussitot)
$(TARGET): $(OBJECTS)
	$(CC) $(OBJECTS) -o $(TARGET)
	rm -f $(OBJECTS)

# Compilation des fichiers objets
%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

# Execution seule sur un message aleatoire (make run NP=8 BORNE=4000000000 TAILLE=1000000 LIGNES=256)
BORNE = 1000000000
TAILLE = 100000
LIGNES = 128
run: $(TARGET)
	$(MPIRUN) -np $(NP) ./$(TARGET) $(BORNE) $(TAILLE) $(LIGNES)

# Nettoyage des fichiers objets
clean:
	rm -f $(OBJECTS)

# Nettoyage complet
fclean: clean
	rm -rf $(TARGET)

# Recompilation complete
re: fclean all

.PHONY: all run clean fclean re
