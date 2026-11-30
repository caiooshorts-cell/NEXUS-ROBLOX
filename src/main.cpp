#include <stdio.h>
#include <orbis/libkernel.h>

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("NEXUS ROBLOX - launcher inicial\n");
    printf("Build tecnico OpenOrbis iniciado.\n");
    printf("Interface grafica e integracao Roblox serao adicionadas nas proximas etapas.\n");
    for (;;) sceKernelUsleep(1000000);
    return 0;
}
