#include "utils.h"
#include "swap.h"


int main(int argc, char* argv[]) {
    if(argc != 2) {
        printf("Uso: ./bin/swap [archivo_config]\n");
        return EXIT_FAILURE;    
    }
    
    t_swap* swap = inicializar_swap(argc, argv);

    verificar_swap(swap);

    enviar_conexion(swap);

    fclose(swap->archivo);
    log_info(swap->logger, "SWAP finalizado por BSOD");
    exit(EXIT_SUCCESS); 
    
    return 0;
}