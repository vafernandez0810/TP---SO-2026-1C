#include "utils.h"
#include <commons/string.h>
#include <commons/config.h>



int main(int argc, char* argv[]) {
    
    t_config* config =  config_create(argv[1]);
    char *logLevel = config_get_string_value(config, "LOG_LEVEL");
 
    char *ipScheduler = config_get_string_value(config, "IP_KERNEL_SCHEDULER");
    char *puertoScheduler = config_get_string_value(config, "PUERTO_KERNEL_SCHEDULER");

    t_log* logger = log_create("io.log", "I/O", true, logLevelFromString(logLevel));
    
    log_info(logger, "IP: %s", ipScheduler);
    log_info(logger, "Puerto: %s", puertoScheduler);
    int socket_scheduler = crear_conexion(ipScheduler, puertoScheduler);

    //t_paquete *paquete = crear_paquete(2);
    //t_buffer *buffer = crear_buffer();
    log_info(logger, "Todo ok, por ahora..."); 
    //enviar_paquete(paquete, socket_scheduler);


    return 0;
}
