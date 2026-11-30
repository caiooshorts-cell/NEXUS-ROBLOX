#include <stdio.h>
#include <orbis/libkernel.h>

/*
 * NEXUS ROBLOX - ponto de entrada inicial.
 * Esta versao valida a cadeia OpenOrbis -> ELF -> SELF -> PKG.
 * A interface grafica, suporte ao DualShock 4 e a abertura do Roblox
 * ainda serao implementados e testados em etapas posteriores.
 */
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("\\n========================================\\n");
    printf("             NEXUS ROBLOX               \\n");
    printf("========================================\\n");
    printf("Launcher homebrew inicial carregado.\\n");
    printf("Proxima etapa: interface e controle.\\n");
    printf("A abertura do Roblox ainda nao esta implementada.\\n");
    for (;;) {
        sceKernelUsleep(1000000);
    }
    return 0;
}
