# Makefile du Projet 2 - RSA (version CUDA)

NVCC = nvcc
# native : compile pour le GPU de la machine (RTX 3060 Laptop = sm_86)
ARCH = native
NVCCFLAGS = -O2 -arch=$(ARCH)
TARGET = rsa_cuda

SRC = main.cu rsa_cuda.cu arithmetique.cu messages.cu
HDR = rsa_cuda.cuh arithmetique.cuh messages.cuh

# Regle par defaut
all: $(TARGET)

$(TARGET): $(SRC) $(HDR)
	$(NVCC) $(NVCCFLAGS) $(SRC) -o $@

# Execution seule sur un message aleatoire (make run BORNE=4000000000 TAILLE=1000000 METHODE=nombre LIGNES=256)
BORNE = 1000000000
TAILLE = 100000
METHODE = warp
T = 256
LIGNES = 128
run: $(TARGET)
	./$(TARGET) $(BORNE) $(TAILLE) $(METHODE) $(T) $(LIGNES)

clean:
	rm -rf $(TARGET)

fclean: clean

re: fclean all

.PHONY: all run clean fclean re
