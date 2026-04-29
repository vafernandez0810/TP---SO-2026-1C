#include "kernel_scheduler.h"

t_kernel_scheduler* inicializar_kernel_scheduler(int argc, char* argv[])
{
    t_kernel_scheduler* ks = malloc(sizeof(t_kernel_scheduler));


    ks->config               = config_create(argv[1]);
    ks->log_level            = config_get_string_value(ks->config, "LOG_LEVEL");
    ks->puerto_escucha       = config_get_string_value(ks->config, "PUERTO_ESCUCHA");
    ks->puerto_kernel_memory = config_get_string_value(ks->config, "PUERTO_KERNEL_MEMORY");
    ks->ip_kernel_memory     = config_get_string_value(ks->config, "IP_KERNEL_MEMORY");
    ks->logger               = log_create("kernel_scheduler.log", "KERNEL_SCHEDULER", true, logLevelFromString(ks->log_level));
    ks->pid_kernel           =  argv[2];

    return ks;
}

void verificar_kernel_scheduler(t_kernel_scheduler* ks)
{
    log_info(ks->logger, "Kernel Scheduler Iniciado Correctamente");
    log_info(ks->logger, "Nivel de lof: %s", ks->log_level);
    log_info(ks->logger, "Puerto de Escucha: %s", ks->puerto_escucha);
    log_info(ks->logger, "Puerto de Kernel Memory: %s", ks->puerto_kernel_memory);
    log_info(ks->logger, "IP Kernel Memory: %s", ks->ip_kernel_memory);
}

// Espera clientes y les crea un hilo
void atender_conexiones(t_kernel_scheduler* ks)
{
    int socket_escucha = ks->socket; 

    while(1)
    {
        log_info(ks->logger, "Esperando Cliente...");
        int socket_cliente = esperar_cliente(socket_escucha);
        log_info(ks->logger, "Cliente conectado");
        

        t_atender_cliente_args* args = malloc(sizeof(t_atender_cliente_args));
        args->socket = socket_cliente;
        args->ks = ks;

        pthread_t hilo_id;

        int hid = pthread_create(&hilo_id, NULL, hilo_atender_cliente, args);

        if (hid != 0) {
            
            log_error(ks->logger, "No se pudo crear el hilo para el cliente");
            free(args);
            close(socket_cliente);
        }

        pthread_detach(hilo_id);
    }
}

// Ejecuta una lógica dependiendo de que cliente es (I/O o CPU)
void* hilo_atender_cliente(void* arg) 
{
    t_atender_cliente_args* args = (t_atender_cliente_args*) arg;
    int socket_cliente = args->socket;
    t_kernel_scheduler* ks = args->ks;

    while(1) {

        t_list* paquete = recibir_paquete(socket_cliente);

        if (paquete == NULL) {
            log_error(ks->logger, "El cliente se desconectó");
            close(socket_cliente);
            return; 
        }

        int codOp = *(int*)list_get(paquete, 0);
        
        switch(codOp)
            {
                case IO_HANDSHAKE:
                {
                    log_info(ks->logger, "El cliente se identifico como I/O");
                    atender_io(args);
                    break;
                }

                case CPU_KS_HANDSHAKE:
                {
                    log_info(ks->logger, "El cliente se identifico como CPU");
                    
                    //enviar PID
                    t_paquete* respuesta = crear_paquete(SCHEDULER_PID);
                    agregar_a_paquete(respuesta, ks->pid_kernel, strlen(ks->pid_kernel) +1);
                    log_info(ks->logger, "agrego el paquete ");

                    enviar_paquete(respuesta, socket_cliente);
                    log_info(ks->logger, "Envio el pid %s a la cpu", ks->pid_kernel);
                    eliminar_paquete(respuesta);

                    //pedido de desconexion
                    respuesta = crear_paquete(PEDIDO_DESCONEXION);
                    enviar_paquete(respuesta, socket_cliente);
                    log_info(ks->logger, "Solicito que CPU se Desconecte");
                    eliminar_paquete(respuesta);
                    break;
                }


                default:
                    log_info(ks->logger, "Código de Op: %d, no encontrado", codOp);
                    list_destroy_and_destroy_elements(paquete, free);
                    free(args);
                    return;

            }
        
        list_destroy_and_destroy_elements(paquete, free);
    }
    free(args);
    return;
}

// Lógica que siguen los I/O para comunicarse con el Planificador
void atender_io(t_atender_cliente_args* args)
{   
    int socket_cliente = args->socket;
    t_kernel_scheduler* ks = args->ks;

    while(1)
    {
        t_list* paquete = recibir_paquete(socket_cliente);

        if (paquete == NULL) {
            log_error(ks->logger, "El cliente se desconectó");
            close(socket_cliente);
            return; 
        }

        int codOp = *(int*)list_get(paquete, 0);

        switch(codOp)
        {
            case IO_REQUEST:
            {
                log_info(ks->logger, "I/O Se conecto correctamente");

                t_paquete* respuesta = crear_paquete(PEDIDO_DESCONEXION);
                enviar_paquete(respuesta, socket_cliente);
                log_info(ks->logger, "Solicito que I/O se Desconecte");
                eliminar_paquete(respuesta);
                list_destroy_and_destroy_elements(paquete, free);
                free(args);
                return;
            }

            default:
            {
                log_info(ks->logger, "Código de operación: %i desconocido", codOp);
                list_destroy_and_destroy_elements(paquete, free);
                free(args);
                return;
            }
        }
        list_destroy_and_destroy_elements(paquete, free);
        free(args);
    }
}

// Lógica que siguen los CPU para comunicarse con el Planificador
void atender_cpu(t_atender_cliente_args* args)
{   
    int socket_cliente = args->socket;
    t_kernel_scheduler* ks = args->ks;

    while(1)
    {
        t_list* paquete = recibir_paquete(socket_cliente);

        if (paquete == NULL) {
            log_error(ks->logger, "El cliente se desconectó");
            close(socket_cliente);
            return; 
        }

        int codOp = *(int*)list_get(paquete, 0);

        switch(codOp)
        {
            case CPU_REQUEST:
            {
                log_info(ks->logger, "CPU Se conecto correctamente");

                t_paquete* respuesta = crear_paquete(PEDIDO_DESCONEXION);
                enviar_paquete(respuesta, socket_cliente);
                log_info(ks->logger, "Solicito que CPU se Desconecte");
                eliminar_paquete(respuesta);
                list_destroy_and_destroy_elements(paquete, free);
                free(args);
                return;
            }

            default:
            {
                log_info(ks->logger, "Código de operación: %i desconocido", codOp);
                list_destroy_and_destroy_elements(paquete, free);
                free(args);
                return;
            }
        }
        list_destroy_and_destroy_elements(paquete, free);
        free(args);
    }
}

// Se conecta con Kernel Memory y les crea un hilo para comunicarse
void enviar_conexion(t_kernel_scheduler* ks)
{
    pthread_t hilo_kernel_memory;
    int hkm = pthread_create(&hilo_kernel_memory, NULL, hilo_crear_conexion, (void*)ks);

    if(hkm != 0){
        log_error(ks->logger, "Error al crear el Hilo de kernel Memory");
        return; 
    }

    pthread_detach(hilo_kernel_memory);
    log_info(ks->logger, "Hilo de conexión a Kernel Memory lanzado");
}

// Ejecuta la lógica de la comunicación entre Planificador y Kernel Memory
void* hilo_crear_conexion(void* arg)
{
    t_kernel_scheduler* ks = (t_kernel_scheduler*) arg;

    int socket_kernel_memory = crear_conexion(ks->ip_kernel_memory, ks->puerto_kernel_memory);

    if (socket_kernel_memory == -1) {
        log_error(ks->logger, "No pude conectarme al Kernel Memory");
        return NULL;
    }

    log_info(ks->logger, "Conexion Establecida con Kernel Memory");

    t_paquete* paquete = crear_paquete(KS_HANDSHAKE);
    enviar_paquete(paquete, socket_kernel_memory);
    eliminar_paquete(paquete);
    log_info(ks->logger, "HNDSHAKE enviado");

    while(1)
    {
        t_list* respuesta = recibir_paquete(socket_kernel_memory);

        if (respuesta == NULL) {
            log_error(ks->logger, "Se perdió la conexión con Kernel Memory");
            break;
        }

        int codOp = *(int*)list_get(respuesta, 0);

        switch(codOp)
        {
            case PEDIDO_DESCONEXION:
                log_info(ks->logger, "Kernel Memory me pide desconectarme");
                list_destroy_and_destroy_elements(respuesta, free);
                return NULL;

            default:
                log_info(ks->logger, "Código %d no reconocido", codOp); 
                break;   
        }
        list_destroy_and_destroy_elements(respuesta, free);
    }

    liberar_conexion(socket_kernel_memory);
    return NULL;
}


