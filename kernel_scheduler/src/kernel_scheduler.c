#include "kernel_scheduler.h"

t_kernel_scheduler* inicializar_kernel_scheduler(int argc, char* argv[])
{
    t_kernel_scheduler* ks = malloc(sizeof(t_kernel_scheduler));

    ks->config                 = config_create(argv[1]);
    ks->log_level              = config_get_string_value(ks->config, "LOG_LEVEL");
    ks->puerto_escucha         = config_get_string_value(ks->config, "PUERTO_ESCUCHA");
    ks->puerto_kernel_memory   = config_get_string_value(ks->config, "PUERTO_KERNEL_MEMORY");
    ks->ip_kernel_memory       = config_get_string_value(ks->config, "IP_KERNEL_MEMORY");
    ks->logger                 = log_create("kernel_scheduler.log", "KERNEL_SCHEDULER", true, logLevelFromString(ks->log_level));
    ks->algoritmo_planificador = config_get_string_value(ks->config, "PLANIFICATION_ALGORITHM");
    ks->quantum                = config_get_int_value(ks->config, "RR_QUANTUM");
    ks->suspension_timeout     = config_get_int_value(ks->config, "SUSPENSION_TIMEOUT");
    ks->algoritmos_por_cola    = config_get_array_value(ks->config, "QUEUES_ALGORITHMS");

    int cantidad = 0;
    if (ks->algoritmos_por_cola != NULL) {
        while(ks->algoritmos_por_cola[cantidad] != NULL) {
            cantidad++;
        }
    }
    ks->cantidad_colas = cantidad;

    char* preemption_str = config_get_string_value(ks->config, "QUEUE_PREEMPTION");
    ks->queue_preemption = (preemption_str != NULL && strcmp(preemption_str, "TRUE") == 0);

    return ks;
}

void verificar_kernel_scheduler(t_kernel_scheduler* ks)
{
    log_info(ks->logger, "Kernel Scheduler Iniciado Correctamente");
    log_info(ks->logger, "Nivel de log: %s", ks->log_level);
    log_info(ks->logger, "Puerto de Escucha: %s", ks->puerto_escucha);
    log_info(ks->logger, "Puerto de Kernel Memory: %s", ks->puerto_kernel_memory);
    log_info(ks->logger, "IP Kernel Memory: %s", ks->ip_kernel_memory);
    log_info(ks->logger, "Algoritmo de Planificación: %s", ks->algoritmo_planificador);
    log_info(ks->logger, "Quantum en milisegundos: %i", ks->quantum);
    log_info(ks->logger, "Queue Preemption: %s", ks->queue_preemption ? "Activado" : "Desactivado");
    log_info(ks->logger, "Cantidad de Colas Detectadas: %d", ks->cantidad_colas);
    log_info(ks->logger, "Tiempo de Suspención: %i", ks->suspension_timeout);
    
    for(int i = 0; i < ks->cantidad_colas; i++) {
        log_info(ks->logger, " -> Nivel %d: Algoritmo %s", i, ks->algoritmos_por_cola[i]);
    }
}

// Inicializa las colas CMN
void inicializar_listas_cmn(t_kernel_scheduler* ks) 
{
    colas_multinivel = malloc(sizeof(t_list*) * ks->cantidad_colas);
    
    for (int i = 0; i < ks->cantidad_colas; i++) {
        colas_multinivel[i] = list_create();
    }
    
    pthread_mutex_init(&mutex_colas_multinivel, NULL);
}

// Espera clientes y les crea un hilo
void atender_conexiones(t_kernel_scheduler* ks)
{
    int socket_escucha = ks->socket; 

    while(1)
    {
        int socket_cliente = esperar_cliente(socket_escucha);
    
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
            return NULL; 
        }

        int codOp = *(int*)list_get(paquete, 0);
        
        switch(codOp)
            {
                case IO_HANDSHAKE:
                {
                    atender_io(args);
                    break;
                }

                case CPU_KS_HANDSHAKE:
                {
                    atender_cpu(args);
                    break;
                }


                default:
                    log_info(ks->logger, "Código de Op: %d, no encontrado", codOp);
                    list_destroy_and_destroy_elements(paquete, free);
                    free(args);
                    return NULL;

            }
        
        list_destroy_and_destroy_elements(paquete, free);
    }
    free(args);
    return NULL;
}

// Lógica que siguen los I/O para comunicarse con el Planificador
void atender_io(t_atender_cliente_args* args)
{   
    int socket_cliente = args->socket;
    t_kernel_scheduler* ks = args->ks;
    
    // Liberamos la estructura de argumentos ni bien extraemos los datos 
    // para evitar fugas de memoria en el hilo llamador.
    free(args); 

    t_interfaz_io* mi_interfaz = NULL;

    // =========================================================================
    // FASE 1: HANDSHAKE DE CONEXIÓN (Se ejecuta una única vez)
    // =========================================================================
    t_list* paquete_hs = recibir_paquete(socket_cliente);
    if (paquete_hs == NULL) {
        log_error(ks->logger, "Error de comunicación durante el Handshake de una I/O");
        close(socket_cliente);
        return;
    }

    int codOp_hs = *(int*)list_get(paquete_hs, 0);
    
    if (codOp_hs == TIPO_IO) {
        char* tipo = (char*)list_get(paquete_hs, 1);

        // Creamos dinámicamente la estructura administrativa para esta interfaz
        mi_interfaz = malloc(sizeof(t_interfaz_io));
        mi_interfaz->tipo = string_duplicate(tipo);
        mi_interfaz->socket_conexion = socket_cliente;
        mi_interfaz->ocupado = false;
        mi_interfaz->cola_bloqueados = list_create();
        pthread_mutex_init(&(mi_interfaz->mutex_interfaz), NULL);

        // Registramos la nueva interfaz en el padrón global de dispositivos del Kernel
        pthread_mutex_lock(&mutex_lista_interfaces_io);
        list_add(lista_interfaces_io, mi_interfaz);
        pthread_mutex_unlock(&mutex_lista_interfaces_io);

        log_info(ks->logger, "Interfaz de I/O '%s' registrada y escuchando eventos...", mi_interfaz->tipo);
    } 
    else {
        log_error(ks->logger, "Protocolo inválido. Se esperaba IO_HANDSHAKE y llegó OpCode: %d", codOp_hs);
        list_destroy_and_destroy_elements(paquete_hs, free);
        close(socket_cliente);
        return;
    }
    list_destroy_and_destroy_elements(paquete_hs, free);


    // =========================================================================
    // FASE 2: BUCLE PRINCIPAL DE EVENTOS (Escucha asincrónica persistente)
    // =========================================================================
    while(1)
    {
        t_list* paquete = recibir_paquete(socket_cliente);

        if (paquete == NULL) {
            log_error(ks->logger, "La interfaz I/O '%s' se desconectó abruptamente", mi_interfaz->tipo);
            close(socket_cliente);
            return; 
        }

        int codOp = *(int*)list_get(paquete, 0);

        switch(codOp)
        {
            case IO_DONE:
            {
                int pid_finalizado = *(int*)list_get(paquete, 1);

                if (strcmp(mi_interfaz->tipo, "STDIN") == 0) {
                    
                    // Extraemos el tamaño y el texto según el nuevo formato
                    uint32_t tamanio = *(uint32_t*)list_get(paquete, 2);
                    char* texto_ingresado = (char*)list_get(paquete, 3);
                    
                    log_info(ks->logger, "PID %d leyó por teclado: %s", pid_finalizado, texto_ingresado);
                    
                    t_pcb* pcb = buscar_pcb_por_pid(pid_finalizado);
                    if (pcb != NULL) {
                        pthread_mutex_lock(&pcb->mutex_pcb);
                        uint32_t direccion_logica = pcb->direccion_logica_io;
                        pthread_mutex_unlock(&pcb->mutex_pcb);

                        // Impactamos físicamente en las páginas de la RAM
                        pedir_escritura_memoria(pid_finalizado, direccion_logica, tamanio, texto_ingresado, ks);
                    } else {
                        log_error(ks->logger, "IO_DONE de STDIN para un PID inexistente: %d", pid_finalizado);
                    }
                }

                finalizar_io(mi_interfaz, ks);

                break;
            }

            default:
            {
                log_warning(ks->logger, "OpCode: %d desconocido recibido en el canal de I/O", codOp);
                break;
            }
        }
        
        // Limpieza fundamental de la lista del paquete en cada ciclo del bucle
        list_destroy_and_destroy_elements(paquete, free);
    }
}

// Lógica que siguen los CPU para comunicarse con el Planificador
void atender_cpu(t_atender_cliente_args* args)
{   
    int socket_cliente = args->socket;
    t_kernel_scheduler* ks = args->ks;

    t_cpu* nuevo_cpu = NULL;

    while(1)
    {
        t_list* paquete = recibir_paquete(socket_cliente);

        if (paquete == NULL) {
            log_error(ks->logger, "La CPU con socket %d se desconectó", socket_cliente);
            
            t_cpu* cpu_desconectada = buscar_cpu_por_socket(socket_cliente);
            
            if (cpu_desconectada != NULL && cpu_desconectada->pcb_actual != NULL) {
                t_pcb* pcb_a_finalizar = cpu_desconectada->pcb_actual;
                int pid = pcb_a_finalizar->pid;

                log_info(ks->logger, "## (%d) Finaliza por desconexión de CPU", pid);

                // 1. Notificar a Kernel Memory para liberar estructuras
                                t_paquete* p = crear_paquete(KS_FINALIZAR_PROCESO);
                agregar_a_paquete(p, &pid, sizeof(int));

                t_list* resp = enviar_y_esperar_respuesta_memoria(p, ks);
                int codOp_resp = *(int*)list_get(resp, 0);

                if (codOp_resp != KM_OK) {
                    log_error(ks->logger, "## (%d) Kernel Memory no pudo liberar sus estructuras", pid);
                }
                list_destroy_and_destroy_elements(resp, free);

                // Ahora sí lo sacamos de todas las estructuras administrativas del KS y lo liberamos
                pthread_mutex_lock(&mutex_cola_exit);
                list_remove_element(cola_exit, pcb_a_finalizar);
                pthread_mutex_unlock(&mutex_cola_exit);

                pthread_mutex_lock(&mutex_lista_procesos_global);
                list_remove_element(lista_procesos_global, pcb_a_finalizar);
                pthread_mutex_unlock(&mutex_lista_procesos_global);

                log_info(ks->logger, "## (%d) finalizó su ejecución con motivo CPU Desconectado", pid);

                destruir_pcb(pcb_a_finalizar);
            }

            // 4. Quitar la CPU de la lista de CPUs activas
            if (cpu_desconectada != NULL) {
                pthread_mutex_lock(&mutex_lista_cpu);
                list_remove_element(lista_cpu, cpu_desconectada);
                pthread_mutex_unlock(&mutex_lista_cpu);
                free(cpu_desconectada);
            }

            close(socket_cliente);
            return; 
        }

        int codOp = *(int*)list_get(paquete, 0);

        switch(codOp)
        {
            case CPU_ID:
            {   
                int id_recibido = *(int*)list_get(paquete, 1);
               
                nuevo_cpu = registrar_nueva_cpu(socket_cliente, id_recibido);

                pthread_mutex_lock(&mutex_lista_cpu);
                list_add(lista_cpu, nuevo_cpu);
                pthread_mutex_unlock(&mutex_lista_cpu);
            
                log_info(ks->logger, "CPU %d registrada y lista para trabajar", nuevo_cpu->id_cpu);
                
                sem_post(&sem_cpu_libre);
                
                break;
            }

            case INIT_PROC:
            {
                t_pcb* pcb_actual = nuevo_cpu->pcb_actual;

                log_info(ks->logger,"## (%d) Solicitó syscall: INIT_PROC",pcb_actual->pid);

                char* path_script = list_get(paquete, 1);
                int prioridad = *(int*)list_get(paquete, 2);

                crear_proceso_nuevo(path_script, prioridad, ks);

                pthread_mutex_lock(&mutex_lista_cpu);
                nuevo_cpu->pcb_actual = NULL;
                pthread_mutex_unlock(&mutex_lista_cpu);

        
                pthread_mutex_lock(&mutex_cola_ready);
                pthread_mutex_lock(&(pcb_actual->mutex_pcb));
                pcb_actual->estado = ESTADO_READY;
                list_add(cola_ready, pcb_actual);
                pthread_mutex_unlock(&(pcb_actual->mutex_pcb));
                pthread_mutex_unlock(&mutex_cola_ready);
                
                log_info(ks->logger, "## (%d) Pasa del estado EXEC al estado READY", pcb_actual->pid);
                sem_post(&sem_procesos_en_ready);
                sem_post(&sem_cpu_libre);

                break;
            }

            case EXIT_PROCESS:
            {
                t_pcb* pcb_terminado = nuevo_cpu->pcb_actual;

                if (pcb_terminado == NULL) {
                    log_error(ks->logger, "Llegó un EXIT pero la CPU no tenía proceso asignado");
                    break;
                }

                int pid_terminado = pcb_terminado->pid;

                pthread_mutex_lock(&mutex_cola_exit);
                pthread_mutex_lock(&pcb_terminado->mutex_pcb);
                pcb_terminado->estado = ESTADO_EXIT;
                list_add(cola_exit, pcb_terminado);
                pthread_mutex_unlock(&pcb_terminado->mutex_pcb);
                pthread_mutex_unlock(&mutex_cola_exit);

                log_info(ks->logger, "## (%d) Pasa del estado EXEC al estado EXIT", pid_terminado);

                pthread_mutex_lock(&mutex_lista_cpu);
                nuevo_cpu->pcb_actual = NULL;
                pthread_mutex_unlock(&mutex_lista_cpu);
                sem_post(&sem_cpu_libre);

                // Le pedimos a Kernel Memory que libere segmentos, contexto e instrucciones del PID
                t_paquete* p = crear_paquete(KS_FINALIZAR_PROCESO);
                agregar_a_paquete(p, &pid_terminado, sizeof(int));

                t_list* resp = enviar_y_esperar_respuesta_memoria(p, ks);
                int codOp_resp = *(int*)list_get(resp, 0);

                if (codOp_resp != KM_OK) {
                    log_error(ks->logger, "## (%d) Kernel Memory no pudo liberar sus estructuras", pid_terminado);
                }
                list_destroy_and_destroy_elements(resp, free);

                // Ahora sí lo sacamos de todas las estructuras administrativas del KS y lo liberamos
                pthread_mutex_lock(&mutex_cola_exit);
                list_remove_element(cola_exit, pcb_terminado);
                pthread_mutex_unlock(&mutex_cola_exit);

                pthread_mutex_lock(&mutex_lista_procesos_global);
                list_remove_element(lista_procesos_global, pcb_terminado);
                pthread_mutex_unlock(&mutex_lista_procesos_global);

                log_info(ks->logger, "## (%d) finalizó su ejecución con motivo de EXIT", pid_terminado);

                destruir_pcb(pcb_terminado);

                break;
            }

            case CPU_LIBRE:
            {
                t_pcb* pcb_desalojado = nuevo_cpu->pcb_actual;
                if (pcb_desalojado == NULL) {
                    log_error(ks->logger, "Llegó un desalojo pero la CPU %d no tenía proceso", nuevo_cpu->id_cpu);
                    break;
                }

                pthread_mutex_lock(&mutex_compactacion);
                bool es_por_compactacion = compactacion_en_curso;
                pthread_mutex_unlock(&mutex_compactacion);

                pthread_mutex_lock(&mutex_lista_cpu);
                nuevo_cpu->pcb_actual = NULL;
                pthread_mutex_unlock(&mutex_lista_cpu);

                pthread_mutex_lock(&mutex_cola_ready);
                pthread_mutex_lock(&pcb_desalojado->mutex_pcb);
                pcb_desalojado->estado = ESTADO_READY;
                pthread_mutex_unlock(&pcb_desalojado->mutex_pcb);

                if (es_por_compactacion)
                    list_add_in_index(cola_ready, 0, pcb_desalojado); 
                else
                    list_add(cola_ready, pcb_desalojado);
                pthread_mutex_unlock(&mutex_cola_ready);

                log_info(ks->logger, "## (%d) Pasa del estado EXEC al estado READY", pcb_desalojado->pid);

                sem_post(&sem_procesos_en_ready);
                sem_post(&sem_cpu_libre);

                if (es_por_compactacion) {
                    pthread_mutex_lock(&mutex_compactacion);
                    cpus_pendientes_desalojo--;
                    pthread_cond_broadcast(&cond_compactacion);
                    pthread_mutex_unlock(&mutex_compactacion);
                }

                break;
            }

            case MUTEX_CREATE:
            {
                t_pcb* pcb_actual = nuevo_cpu->pcb_actual;

                if (pcb_actual == NULL) {
                    log_error(ks->logger, "Llegó un MUTEX_CREATE pero la CPU %d no tenía proceso", nuevo_cpu->id_cpu);
                    break;
                }

                // 1. Extraemos el parámetro (Asumiendo que el nombre viene en el índice 1)
                char* nombre_mutex = (char*)list_get(paquete, 1);

                log_info(ks->logger, "## (%d) Solicitó MUTEX_CREATE para '%s'", pcb_actual->pid, nombre_mutex);

                // 2. Ejecutamos la acción administrativa
                crear_mutex(nombre_mutex, ks);

                // 3. Liberamos la CPU
                pthread_mutex_lock(&mutex_lista_cpu);
                nuevo_cpu->pcb_actual = NULL;
                pthread_mutex_unlock(&mutex_lista_cpu);

                // 4. Como crear un mutex no bloquea, el proceso vuelve a READY directo acá
                pthread_mutex_lock(&mutex_cola_ready);
                pthread_mutex_lock(&(pcb_actual->mutex_pcb));
                pcb_actual->estado = ESTADO_READY;
                list_add(cola_ready, pcb_actual);
                pthread_mutex_unlock(&(pcb_actual->mutex_pcb));
                pthread_mutex_unlock(&mutex_cola_ready);
                
                log_info(ks->logger, "## (%d) Pasa del estado EXEC al estado READY", pcb_actual->pid);
                sem_post(&sem_procesos_en_ready);
                sem_post(&sem_cpu_libre);

                break;
            }

            case MUTEX_LOCK:
            {
                t_pcb* pcb_actual = nuevo_cpu->pcb_actual;

                if (pcb_actual == NULL) {
                    log_error(ks->logger, "Llegó un MUTEX_LOCK pero la CPU %d no tenía proceso", nuevo_cpu->id_cpu);
                    break;
                }

                char* nombre_mutex = (char*)list_get(paquete, 1);
                
                log_info(ks->logger, "## (%d) Solicitó MUTEX_LOCK para '%s'", pcb_actual->pid, nombre_mutex);

                // 1. Liberamos la CPU de inmediato
                pthread_mutex_lock(&mutex_lista_cpu);
                nuevo_cpu->pcb_actual = NULL;
                pthread_mutex_unlock(&mutex_lista_cpu);

                // 2. Derivamos la lógica a la función acorazada que armamos antes.
                // Esta función se encarga por sí sola de mandar el PCB a READY o a BLOCKED.
                tomar_mutex(nombre_mutex, pcb_actual, ks);

                sem_post(&sem_cpu_libre);

                break;
            }

            case MUTEX_UNLOCK:
            {
                t_pcb* pcb_actual = nuevo_cpu->pcb_actual;

                if (pcb_actual == NULL) {
                    log_error(ks->logger, "Llegó un MUTEX_UNLOCK pero la CPU %d no tenía proceso", nuevo_cpu->id_cpu);
                    break;
                }

                char* nombre_mutex = (char*)list_get(paquete, 1);
                
                log_info(ks->logger, "## (%d) Solicitó MUTEX_UNLOCK para '%s'", pcb_actual->pid, nombre_mutex);

                // 1. Liberamos la CPU
                pthread_mutex_lock(&mutex_lista_cpu);
                nuevo_cpu->pcb_actual = NULL;
                pthread_mutex_unlock(&mutex_lista_cpu);

                // 2. Derivamos la lógica. La función ya se encarga de mandar al liberador 
                // de vuelta a READY y de despertar al próximo dueño si lo hubiera.
                liberar_mutex(nombre_mutex, pcb_actual, ks);
                sem_post(&sem_cpu_libre);

                break;
            }

            case SLEEP:
            {
                t_pcb* pcb = nuevo_cpu->pcb_actual;

                int milisegundos = *(int*)list_get(paquete, 1);
                
                pthread_mutex_lock(&pcb->mutex_pcb);
                pcb->estado = ESTADO_BLOCK;
                pthread_mutex_unlock(&pcb->mutex_pcb);

                t_paquete* parametros = crear_paquete(IO_REQUEST);
                agregar_a_paquete(parametros, &pcb->pid, sizeof(int));
                agregar_a_paquete(parametros, &milisegundos, sizeof(int));

                solicitar_io("SLEEP", pcb, parametros, ks);

                pthread_mutex_lock(&mutex_lista_cpu);
                nuevo_cpu->pcb_actual = NULL;
                pthread_mutex_unlock(&mutex_lista_cpu);
                sem_post(&sem_cpu_libre);

                break;
            }

            case STDIN:
            {
                t_pcb* pcb_actual = nuevo_cpu->pcb_actual;

                if (pcb_actual == NULL) {
                    log_error(ks->logger, "Llegó un STDIN pero la CPU %d no tenía proceso", nuevo_cpu->id_cpu);
                    break;
                }

                // Mismo formato que SLEEP: [codOp, direccion_logica, tamaño]
                uint32_t direccion_logica = *(uint32_t*)list_get(paquete, 1);
                uint32_t size_a_leer      = *(uint32_t*)list_get(paquete, 2);

                log_info(ks->logger, "## (%d) - Solicitó syscall: STDIN", pcb_actual->pid);

                // Guardamos la dirección lógica: la vamos a necesitar recién cuando
                // el usuario termine de tipear (en el IO_DONE, otro hilo).
                pthread_mutex_lock(&pcb_actual->mutex_pcb);
                pcb_actual->direccion_logica_io = direccion_logica;
                pthread_mutex_unlock(&pcb_actual->mutex_pcb);

                pthread_mutex_lock(&mutex_lista_cpu);
                nuevo_cpu->pcb_actual = NULL;
                pthread_mutex_unlock(&mutex_lista_cpu);
                sem_post(&sem_cpu_libre);

                t_paquete* paquete_para_io = crear_paquete(IO_REQUEST);
                agregar_a_paquete(paquete_para_io, &(pcb_actual->pid), sizeof(int));
                agregar_a_paquete(paquete_para_io, &size_a_leer, sizeof(uint32_t));

                solicitar_io("STDIN", pcb_actual, paquete_para_io, ks);

                break;
            }

            case STDOUT:
            {
                t_pcb* pcb_actual = nuevo_cpu->pcb_actual;

                if (pcb_actual == NULL) {
                    log_error(ks->logger, "Llegó un STDOUT pero la CPU %d no tenía proceso", nuevo_cpu->id_cpu);
                    break;
                }

                uint32_t direccion_logica = *(uint32_t*)list_get(paquete, 1);
                uint32_t size_a_imprimir  = *(uint32_t*)list_get(paquete, 2);
                int pid = pcb_actual->pid;

                log_info(ks->logger, "## (%d) - Solicitó syscall: STDOUT", pid);

                pthread_mutex_lock(&mutex_lista_cpu);
                nuevo_cpu->pcb_actual = NULL;
                pthread_mutex_unlock(&mutex_lista_cpu);
                sem_post(&sem_cpu_libre);

                // Le pedimos los bytes a Kernel Memory (bloquea este hilo, no la CPU)
                char* texto_a_imprimir = pedir_lectura_memoria(pid, direccion_logica, size_a_imprimir, ks);

                if (texto_a_imprimir == NULL) {
                    log_error(ks->logger, "## (%d) No se pudo leer memoria para STDOUT", pid);
                    break;
                }

                t_paquete* paquete_para_io = crear_paquete(IO_REQUEST);
                agregar_a_paquete(paquete_para_io, &pid, sizeof(int));
                agregar_a_paquete(paquete_para_io, &size_a_imprimir, sizeof(uint32_t));
                agregar_a_paquete(paquete_para_io, texto_a_imprimir, size_a_imprimir);

                solicitar_io("STDOUT", pcb_actual, paquete_para_io, ks);

                free(texto_a_imprimir);
                break;
            }
            
            case MEM_ALLOC:
            {
                t_pcb* pcb_actual = nuevo_cpu->pcb_actual;
                log_info(ks->logger, "## (%d) - Solicitó syscall: MEM_ALLOC", pcb_actual->pid);

                int id_segmento = *(int*)list_get(paquete, 1);
                int tamanio = *(int*)list_get(paquete, 2);

                t_paquete* datos = crear_paquete(MEM_ALLOC);
                agregar_a_paquete(datos, &pcb_actual->pid, sizeof(int));
                agregar_a_paquete(datos, &id_segmento, sizeof(int));
                agregar_a_paquete(datos, &tamanio, sizeof(int));

                t_list* respuesta = enviar_y_esperar_respuesta_memoria(datos, ks);
                int codOp = *(int*)list_get(respuesta, 0);
                list_destroy_and_destroy_elements(respuesta, free);

                if (codOp == KM_OK) {
                    retomar_ejecucion_en_cpu(pcb_actual, nuevo_cpu, ks);
                }
                else if (codOp == KM_COMPACTAR) {
                    ejecutar_compactacion(ks, pcb_actual, id_segmento, tamanio, nuevo_cpu);
                }
                else if(codOp == KM_OUT_OF_MEMORY)
                {
                    int pid_finalizado = pcb_actual->pid;

                    // 1. Pasamos el proceso a estado EXIT
                    pthread_mutex_lock(&mutex_cola_exit);
                    pthread_mutex_lock(&pcb_actual->mutex_pcb);
                    pcb_actual->estado = ESTADO_EXIT;
                    list_add(cola_exit, pcb_actual);
                    pthread_mutex_unlock(&pcb_actual->mutex_pcb);
                    pthread_mutex_unlock(&mutex_cola_exit);

                    log_info(ks->logger, "## (%d) Pasa del estado EXEC al estado EXIT", pid_finalizado);

                    // 2. Liberamos la CPU para que se pueda planificar otro proceso
                    pthread_mutex_lock(&mutex_lista_cpu);
                    nuevo_cpu->pcb_actual = NULL;
                    pthread_mutex_unlock(&mutex_lista_cpu);
                    sem_post(&sem_cpu_libre);

                    // 3. Solicitamos a Kernel Memory que elimine los segmentos y estructuras
                    t_paquete* p_finalizar = crear_paquete(KS_FINALIZAR_PROCESO);
                    agregar_a_paquete(p_finalizar, &pid_finalizado, sizeof(int));

                    t_list* resp_finalizar = enviar_y_esperar_respuesta_memoria(p_finalizar, ks);
                    int codOp_resp = *(int*)list_get(resp_finalizar, 0);

                    if (codOp_resp != KM_OK) {
                        log_error(ks->logger, "## (%d) Kernel Memory falló al liberar estructuras tras OUT OF MEMORY", pid_finalizado);
                    }
                    list_destroy_and_destroy_elements(resp_finalizar, free);

                    // 4. Limpiamos al proceso de nuestras listas administrativas del Scheduler
                    pthread_mutex_lock(&mutex_cola_exit);
                    list_remove_element(cola_exit, pcb_actual);
                    pthread_mutex_unlock(&mutex_cola_exit);

                    pthread_mutex_lock(&mutex_lista_procesos_global);
                    list_remove_element(lista_procesos_global, pcb_actual);
                    pthread_mutex_unlock(&mutex_lista_procesos_global);

                    // 5. Log mínimo y obligatorio de finalización
                    log_info(ks->logger, "## (%d) finalizó su ejecución con motivo de OUT OF MEMORY", pid_finalizado);

                    // 6. Liberamos la memoria local del PCB
                    destruir_pcb(pcb_actual);
                }
                else {
                    log_error(ks->logger, "## (%d) Error en MEM_ALLOC", pcb_actual->pid);
                }

                break;
            }

            case MEM_FREE:
            {
                t_pcb* pcb_actual = nuevo_cpu->pcb_actual;
                log_info(ks->logger, "## (%d) - Solicitó syscall: MEM_FREE", pcb_actual->pid);

                int id_segmento = *(int*)list_get(paquete, 1);

                t_paquete* datos = crear_paquete(MEM_FREE);
                agregar_a_paquete(datos, &pcb_actual->pid, sizeof(int));
                agregar_a_paquete(datos, &id_segmento, sizeof(int));

                t_list* respuesta = enviar_y_esperar_respuesta_memoria(datos, ks);
                int codOp = *(int*)list_get(respuesta, 0);
                list_destroy_and_destroy_elements(respuesta, free);

                if (codOp != KM_OK) {
                    log_error(ks->logger, "## (%d) Error en MEM_FREE", pcb_actual->pid);
                    break;
                }

                retomar_ejecucion_en_cpu(pcb_actual, nuevo_cpu, ks);

                intentar_desuspender_procesos(ks);

                break;
            }

            case KM_SEG_FAULT: 
            {
                t_pcb* pcb_actual = nuevo_cpu->pcb_actual;
                if (pcb_actual != NULL) {
                    int pid_actual = pcb_actual->pid;
                    
                    // 1. Log del error obligatorio
                    log_error(ks->logger, "## (%d) Finaliza por SEGMENTATION FAULT", pid_actual);

                    // 2. Limpieza de estructuras 
                    pthread_mutex_lock(&mutex_cola_exit);
                    pthread_mutex_lock(&pcb_actual->mutex_pcb);
                    pcb_actual->estado = ESTADO_EXIT;
                    list_add(cola_exit, pcb_actual);
                    pthread_mutex_unlock(&pcb_actual->mutex_pcb);
                    pthread_mutex_unlock(&mutex_cola_exit);

                    log_info(ks->logger, "## (%d) Pasa del estado EXEC al estado EXIT", pid_actual);

                    // Solicitamos a Kernel Memory que elimine los segmentos y estructuras
                    t_paquete* p_finalizar = crear_paquete(KS_FINALIZAR_PROCESO);
                    agregar_a_paquete(p_finalizar, &pid_actual, sizeof(int));

                    t_list* resp_finalizar = enviar_y_esperar_respuesta_memoria(p_finalizar, ks);
                    int codOp_resp = *(int*)list_get(resp_finalizar, 0);

                    if (codOp_resp != KM_OK) {
                        log_error(ks->logger, "## (%d) Kernel Memory falló al liberar estructuras tras SEG_FAULT", pid_actual);
                    }
                    list_destroy_and_destroy_elements(resp_finalizar, free);

                    // Limpiamos al proceso de nuestras listas administrativas del Scheduler
                    pthread_mutex_lock(&mutex_cola_exit);
                    list_remove_element(cola_exit, pcb_actual);
                    pthread_mutex_unlock(&mutex_cola_exit);

                    pthread_mutex_lock(&mutex_lista_procesos_global);
                    list_remove_element(lista_procesos_global, pcb_actual);
                    pthread_mutex_unlock(&mutex_lista_procesos_global);
                    
                    // 3. Liberar cpu
                    pthread_mutex_lock(&mutex_lista_cpu);
                    nuevo_cpu->pcb_actual = NULL;
                    pthread_mutex_unlock(&mutex_lista_cpu);
                    sem_post(&sem_cpu_libre);

                    // 4. Destrucción total de la memoria del PCB
                    destruir_pcb(pcb_actual);
                }
                break;
            }
            
            default:
            {
                log_info(ks->logger, "Código de operación: %i desconocido", codOp);
                //list_destroy_and_destroy_elements(paquete, free);
                //free(args);
                //return;
                break;
            }
        }
        list_destroy_and_destroy_elements(paquete, free);
    }
    free(args);
}

// Se conecta con Kernel Memory y les crea un hilo para comunicarse
void enviar_conexion(t_kernel_scheduler* ks)
{
    // Creamos la conexión y la guardamos directamente en el contexto global
    ks->socket_kernel_memory = crear_conexion(ks->ip_kernel_memory, ks->puerto_kernel_memory);

    // Verificamos si falló
    if(ks->socket_kernel_memory == -1){
        log_error(ks->logger, "Error: No se pudo conectar al Kernel Memory (IP: %s, Puerto: %s)", 
                  ks->ip_kernel_memory, ks->puerto_kernel_memory);
                  
        // Como el Scheduler no puede vivir sin la memoria, acá suele ser 
        // buena práctica abortar el programa con un exit(EXIT_FAILURE);
        return; 
    }

    t_paquete* handshake = crear_paquete(KS_HANDSHAKE);
    enviar_paquete(handshake ,ks->socket_kernel_memory);
    eliminar_paquete(handshake);

    log_info(ks->logger, "Conexión establecida con Kernel Memory en el socket %d", ks->socket_kernel_memory);
}

// Crea la estructura de la pcb
t_pcb* crear_pcb(int nuevo_pid, int prioridad_inicial, char* path_script) 
{    
    t_pcb* nuevo_pcb = malloc(sizeof(t_pcb));
    
    if (nuevo_pcb == NULL) {
        return NULL; 
    }

    nuevo_pcb->pid                  = nuevo_pid;
    nuevo_pcb->estado               = ESTADO_NEW;
    nuevo_pcb->prioridad_original   = prioridad_inicial;
    nuevo_pcb->prioridad_actual     = prioridad_inicial; 
    nuevo_pcb->socket_cpu           = -1; 
    nuevo_pcb->recurso_esperado     = NULL; 
    nuevo_pcb->tiempo_ingreso_block = 0;
    nuevo_pcb->path_script          = path_script;
    nuevo_pcb->paquete_io           = NULL;
    nuevo_pcb->direccion_logica_io  = 0;

    pthread_mutex_init(&(nuevo_pcb->mutex_pcb), NULL);

    pthread_mutex_lock(&mutex_lista_procesos_global);
    list_add(lista_procesos_global, nuevo_pcb);
    pthread_mutex_unlock(&mutex_lista_procesos_global);

    return nuevo_pcb;
}

// Pasa procesos nuevos de New a Ready
void* planificador_largo_plazo(void* arg)
{
    t_kernel_scheduler* ks = (t_kernel_scheduler*) arg;

    while(1)
    {
        sem_wait(&sem_procesos_en_new);

        pthread_mutex_lock(&mutex_cola_new); 
        t_pcb* pcb_a_planificar = list_remove(cola_new, 0);
        pthread_mutex_unlock(&mutex_cola_new);

        t_paquete* paquete = crear_paquete(KS_CREAR_PROCESO);

        int pid = pcb_a_planificar->pid;
        char* path = pcb_a_planificar->path_script; 
        agregar_a_paquete(paquete, &pid, sizeof(int)); 
        agregar_a_paquete(paquete, path, strlen(path) + 1); 

        t_list* respuesta = enviar_y_esperar_respuesta_memoria(paquete, ks);
        
        int codOp = *(int*)list_get(respuesta, 0); 


        if(codOp != KM_CONTEXT_OK){ 
           return EXIT_FAILURE;  
        }

        list_destroy_and_destroy_elements(respuesta, free);

        pthread_mutex_unlock(&mutex_comunicacion_memory);

        pthread_mutex_lock(&mutex_cola_ready);
        pthread_mutex_lock(&pcb_a_planificar->mutex_pcb);

        pcb_a_planificar->estado = ESTADO_READY;
        list_add(cola_ready, pcb_a_planificar);

        pthread_mutex_unlock(&pcb_a_planificar->mutex_pcb);
        pthread_mutex_unlock(&mutex_cola_ready);

        log_info(ks->logger, "## (%d) Pasa del estado NEW al estado READY", pcb_a_planificar->pid);

        sem_post(&sem_procesos_en_ready);        
    }
    
    return NULL;
}

// Inicia los hilos para los planificadores
void iniciar_hilos_planificadores(t_kernel_scheduler* ks)
{
    // --- Planificador de Largo Plazo ---
    pthread_t hilo_plp;
    int status_plp = pthread_create(&hilo_plp, NULL, planificador_largo_plazo, (void*) ks);
    
    if (status_plp != 0) {
        log_error(ks->logger, "Fallo al crear el hilo del Planificador de Largo Plazo");
        exit(EXIT_FAILURE); 
    }
    
    pthread_detach(hilo_plp);
    log_info(ks->logger, "Planificador de Largo Plazo en ejecución");

    // --- Planificador de Mediano Plazo ---

    // --- Planificador de Corto Plazo ---

    pthread_t hilo_pcp;
    int status_pcp = pthread_create(&hilo_pcp, NULL, planificador_corto_plazo, (void*) ks);
    
    if (status_pcp != 0) {
        log_error(ks->logger, "Fallo al crear el hilo del Planificador de Corto Plazo");
        exit(EXIT_FAILURE); 
    }
    
    pthread_detach(hilo_pcp);
    log_info(ks->logger, "Planificador de Corto Plazo en ejecución");
}

// Crea un struct para identificar a las cpu
t_cpu* registrar_nueva_cpu(int socket, int id)
{
    t_cpu* nueva_cpu = malloc(sizeof(t_cpu));
    nueva_cpu->id_cpu = id;
    nueva_cpu->socket = socket;
    nueva_cpu->pcb_actual = NULL; 

    return nueva_cpu;
}

// Planificador a corto plazo
void* planificador_corto_plazo(void* arg)
{
    t_kernel_scheduler* ks = (t_kernel_scheduler*) arg;

    while(1)
    {
        sem_wait(&sem_cpu_libre);
        sem_wait(&sem_procesos_en_ready);
        
        // --- NUEVO: GATE DE COMPACTACIÓN ---
        pthread_mutex_lock(&mutex_compactacion);
        while (compactacion_en_curso) {
            pthread_cond_wait(&cond_compactacion, &mutex_compactacion);
        }
        pthread_mutex_unlock(&mutex_compactacion);
        // -----------------------------------

        t_pcb* pcb_a_ejecutar = NULL;
        char* algoritmo_a_usar = NULL; 

        if(strcmp(ks->algoritmo_planificador, "CMN") == 0) 
        {
            enrutar_procesos_hacia_cmn(ks);
            pcb_a_ejecutar = obtener_siguiente_pcb_cmn(ks, &algoritmo_a_usar);
        }
        else if(strcmp(ks->algoritmo_planificador, "FIFO") == 0 || strcmp(ks->algoritmo_planificador, "RR") == 0) 
        {
            pcb_a_ejecutar = obtener_siguiente_pcb_fifo(cola_ready, &mutex_cola_ready);
            algoritmo_a_usar = ks->algoritmo_planificador;
        }

        if (pcb_a_ejecutar == NULL) 
        {
            sem_post(&sem_cpu_libre); 
            continue; 
        }

        t_cpu* cpu_asignada = despachar_pcb_a_cpu(pcb_a_ejecutar, ks);
        
        if(strcmp(algoritmo_a_usar, "RR") == 0) 
        {
            iniciar_hilo_quantum(pcb_a_ejecutar, cpu_asignada, ks);
        }
    }
    return NULL;
}

// Crea un Nuevo Proceso
void crear_proceso_nuevo(char* path_script, int prioridad, t_kernel_scheduler* ks) 
{
    int pid = 0;

    pthread_mutex_lock(&mutex_pid_contador);
    pid_contador++;
    pid = pid_contador;
    pthread_mutex_unlock(&mutex_pid_contador);

    char* path_clonado = string_duplicate(path_script);

    t_pcb* nueva_pcb = crear_pcb(pid, prioridad, path_clonado);

    pthread_mutex_lock(&mutex_cola_new);
    list_add(cola_new, nueva_pcb);
    pthread_mutex_unlock(&mutex_cola_new);

    log_info(ks->logger, "## (%i) Se crea el proceso - Estado: NEW", nueva_pcb->pid);

    sem_post(&sem_procesos_en_new);
}

// Carga el Pid 0 al sistema
void iniciar_pid0(t_kernel_scheduler* ks, char* path_inicial) 
{
    int prioridad_base = 0; 

    crear_proceso_nuevo(path_inicial, prioridad_base, ks);
}

// Busca el próximo a ejecutar con algoritmo FIFO
t_pcb* obtener_siguiente_pcb_fifo(t_list* cola_especifica, pthread_mutex_t* mutex_cola) 
{
    pthread_mutex_lock(mutex_cola);
    t_pcb* pcb_a_ejecutar = NULL;
    
    // Verificamos por seguridad que no esté vacía
    if (!list_is_empty(cola_especifica)) {
        pcb_a_ejecutar = list_remove(cola_especifica, 0); // FIFO: sale el primero (índice 0)
    }
    
    pthread_mutex_unlock(mutex_cola);
    return pcb_a_ejecutar;
}

// Asigna un proceso a una CPU
t_cpu* despachar_pcb_a_cpu(t_pcb* pcb_a_ejecutar, t_kernel_scheduler* ks) 
{
    pthread_mutex_lock(&mutex_lista_cpu);
    t_cpu* cpu_elegida = NULL;

    // Buscamos CPU libre
    for (int i = 0; i < list_size(lista_cpu); i++) {
        t_cpu* cpu_aux = list_get(lista_cpu, i);
        if (cpu_aux->pcb_actual == NULL) { 
            cpu_elegida = cpu_aux;
            break;
        }
    }

    // Asignamos el PCB a la estructura de la CPU
    if (cpu_elegida != NULL) {

        pthread_mutex_lock(&pcb_a_ejecutar->mutex_pcb);
        cpu_elegida->pcb_actual = pcb_a_ejecutar;
        pcb_a_ejecutar->estado = ESTADO_EXEC;
        pcb_a_ejecutar->socket_cpu = cpu_elegida->socket;
        pthread_mutex_unlock(&pcb_a_ejecutar->mutex_pcb);
    }
    pthread_mutex_unlock(&mutex_lista_cpu);

    // Armamos y mandamos el paquete
    t_paquete* paquete_dispatch = crear_paquete(EXEC_PROCESS); 
    int pid_a_enviar = pcb_a_ejecutar->pid;
    
    agregar_a_paquete(paquete_dispatch, &pid_a_enviar, sizeof(int));
    enviar_paquete(paquete_dispatch, cpu_elegida->socket);
    eliminar_paquete(paquete_dispatch);

    log_info(ks->logger, "## (%d) Pasa del estado READY al estado EXEC en CPU %d", 
             pcb_a_ejecutar->pid, cpu_elegida->id_cpu);

    return cpu_elegida; 
}

// Hilo para calcular el uso de Quantum algoritmo RR
void* hilo_timer_quantum(void* arg) 
{
    t_args_quantum* args = (t_args_quantum*) arg;
    
    int tiempo_quantum = args->ks->quantum; 
    
    usleep(tiempo_quantum * 1000); 
    
    pthread_mutex_lock(&mutex_lista_cpu);
    
    if (args->cpu_asignada->pcb_actual != NULL && args->cpu_asignada->pcb_actual->pid == args->pid_a_controlar) 
    {
        int pid = args->pid_a_controlar;
        t_paquete* paq_interrupcion = crear_paquete(INTERRUPCION);
        agregar_a_paquete(paq_interrupcion, &pid, sizeof(int)); 
        enviar_paquete(paq_interrupcion, args->cpu_asignada->socket);
        eliminar_paquete(paq_interrupcion);

        log_info(args->ks->logger, "## (%d) - Desalojado por fin de quantum", args->pid_a_controlar);
    } 
    
    pthread_mutex_unlock(&mutex_lista_cpu);
    
    free(args);
    return NULL;
}

// Disparador de hilo Quantum
void iniciar_hilo_quantum(t_pcb* pcb, t_cpu* cpu, t_kernel_scheduler* ks) 
{
    t_args_quantum* args = malloc(sizeof(t_args_quantum));
    args->ks = ks;
    args->cpu_asignada = cpu;
    args->pid_a_controlar = pcb->pid;
    
    pthread_t hilo_quantum;
    // Creamos el hilo
    if(pthread_create(&hilo_quantum, NULL, hilo_timer_quantum, args) != 0) {
        log_error(ks->logger, "Error al crear el hilo de quantum para PID %d", pcb->pid);
        free(args);
        return;
    }
    
    // Detach para que el SO limpie la basura cuando el hilo termine su ejecución
    pthread_detach(hilo_quantum); 
}

// Buscar PCB por PID
t_pcb* buscar_pcb_por_pid(int pid) 
{
    t_pcb* pcb_encontrado = NULL;

    // Asumiendo que tenés una lista global y su mutex. 
    // Si no la tenés, te recontra recomiendo crearla en tu main.c
    pthread_mutex_lock(&mutex_lista_procesos_global);
    
    for(int i = 0; i < list_size(lista_procesos_global); i++) {
        t_pcb* pcb_aux = list_get(lista_procesos_global, i);
        if(pcb_aux->pid == pid) {
            pcb_encontrado = pcb_aux;
            break;
        }
    }
    
    pthread_mutex_unlock(&mutex_lista_procesos_global);
    
    return pcb_encontrado;
}

// Obtiene PCB según algoritmo CMN
t_pcb* obtener_siguiente_pcb_cmn(t_kernel_scheduler* ks, char** algoritmo_salida) 
{
    pthread_mutex_lock(&mutex_colas_multinivel);
    t_pcb* pcb_a_ejecutar = NULL;
    
    for (int i = 0; i < ks->cantidad_colas; i++) {
        
        if (!list_is_empty(colas_multinivel[i])) { // Usa el array global
            pcb_a_ejecutar = list_remove(colas_multinivel[i], 0);
            *algoritmo_salida = ks->algoritmos_por_cola[i]; 
            break; 
        }
    }
    
    pthread_mutex_unlock(&mutex_colas_multinivel);
    return pcb_a_ejecutar;
}

// Mandar procesos a READY y evaluar Desalojo
void agregar_a_ready(t_pcb* pcb_nuevo, t_kernel_scheduler* ks) 
{
    // 1. Verificamos el algoritmo para saber en qué cola enrutarlo
    if (strcmp(ks->algoritmo_planificador, "CMN") == 0) {
        int nivel = pcb_nuevo->prioridad_actual;
        
        pthread_mutex_lock(&mutex_colas_multinivel);
        list_add(colas_multinivel[nivel], pcb_nuevo);
        pthread_mutex_unlock(&mutex_colas_multinivel);
    } 
    else {
        // Retrocompatibilidad para FIFO y RR
        pthread_mutex_lock(&mutex_cola_ready);
        list_add(cola_ready, pcb_nuevo);
        pthread_mutex_unlock(&mutex_cola_ready);
    }

    // Avisamos al planificador que hay alguien listo
    sem_post(&sem_procesos_en_ready);

    // 2. Lógica de Desalojo (Solo ocurre si es CMN y hay Preemption)
    if (strcmp(ks->algoritmo_planificador, "CMN") == 0 && ks->queue_preemption) 
    {
        pthread_mutex_lock(&mutex_lista_cpu);
        
        for (int i = 0; i < list_size(lista_cpu); i++) {
            t_cpu* cpu_aux = list_get(lista_cpu, i);
            
            if (cpu_aux->pcb_actual != NULL) {
                
                pthread_mutex_lock(&(cpu_aux->pcb_actual->mutex_pcb));
                int prio_corriendo = cpu_aux->pcb_actual->prioridad_actual;
                pthread_mutex_unlock(&(cpu_aux->pcb_actual->mutex_pcb));

                int nivel_nuevo = pcb_nuevo->prioridad_actual;

                if (nivel_nuevo < prio_corriendo) {
                    log_info(ks->logger, "## (%d) Prioridad: %d - Desalojado por cola más prioritaria por el proceso %d con prioridad %d", 
                             cpu_aux->pcb_actual->pid, prio_corriendo, pcb_nuevo->pid, nivel_nuevo);
                    
                    // Empaquetamos la interrupción y la mandamos a esa CPU
                    t_paquete* p = crear_paquete(INTERRUPCION);
                    agregar_a_paquete(p, &cpu_aux->pcb_actual->pid, sizeof(int));
                    enviar_paquete(p, cpu_aux->socket);
                    eliminar_paquete(p);
                    
                    break;
                }
            }
        }
        pthread_mutex_unlock(&mutex_lista_cpu);
    }
}

// Pasar de Cola_ready a las colas de CMN
void enrutar_procesos_hacia_cmn(t_kernel_scheduler* ks) 
{
    pthread_mutex_lock(&mutex_cola_ready);

    // Drenamos todo lo que haya caído en la cola vieja
    while (!list_is_empty(cola_ready)) {
        
        t_pcb* pcb_nuevo = list_remove(cola_ready, 0);
        int nivel = pcb_nuevo->prioridad_actual;

        // 1. Lo mandamos a su sub-cola correspondiente
        pthread_mutex_lock(&mutex_colas_multinivel);
        list_add(colas_multinivel[nivel], pcb_nuevo);
        pthread_mutex_unlock(&mutex_colas_multinivel);

        // 2. Evaluamos Desalojo (Solo si la CPU está ocupada y hay preemption)
        if (ks->queue_preemption) {
            
            pthread_mutex_lock(&mutex_lista_cpu);
            
            for (int i = 0; i < list_size(lista_cpu); i++) {
                t_cpu* cpu_aux = list_get(lista_cpu, i);
                
                if (cpu_aux->pcb_actual != NULL) {
                    
                    pthread_mutex_lock(&(cpu_aux->pcb_actual->mutex_pcb));
                    int prio_corriendo = cpu_aux->pcb_actual->prioridad_actual;
                    pthread_mutex_unlock(&(cpu_aux->pcb_actual->mutex_pcb));

                    if (nivel < prio_corriendo) {
                        log_info(ks->logger, "## (%d) Prioridad: %d - Desalojado por cola más prioritaria por el proceso %d con prioridad %d", 
                                 cpu_aux->pcb_actual->pid, prio_corriendo, pcb_nuevo->pid, nivel);
                        
                        // Gatillamos la interrupción
                        t_paquete* p = crear_paquete(INTERRUPCION);
                        agregar_a_paquete(p, &cpu_aux->pcb_actual->pid, sizeof(int));
                        enviar_paquete(p, cpu_aux->socket);
                        eliminar_paquete(p);
                        
                        break; // Cortamos, ya mandamos el desalojo a esta CPU
                    }
                }
            }
            pthread_mutex_unlock(&mutex_lista_cpu);
        }
    }

    pthread_mutex_unlock(&mutex_cola_ready);
}

// Buscar mutex por nombre
t_mutex_tp* buscar_mutex_por_nombre(char* nombre) 
{
    t_mutex_tp* mutex_encontrado = NULL;
    
    // Bloqueamos la lista global de mutexes para lectura segura
    pthread_mutex_lock(&mutex_lista_mutexes);
    
    // Recorremos la lista completa
    for(int i = 0; i < list_size(lista_mutexes); i++) {
        t_mutex_tp* m = list_get(lista_mutexes, i);
        
        // Usamos strcmp para comparar los strings. Si da 0, son idénticos.
        if(strcmp(m->nombre, nombre) == 0) {
            mutex_encontrado = m;
            break; // Lo encontramos, no hace falta seguir iterando
        }
    }
    
    // Liberamos el candado de la lista
    pthread_mutex_unlock(&mutex_lista_mutexes);
    
    // Retorna el puntero al mutex, o NULL si recorrió todo y no lo encontró
    return mutex_encontrado;
}

// Compara prioridades
bool comparador_prioridades_pcb(void* a, void* b) {
    t_pcb* pcb1 = (t_pcb*)a;
    t_pcb* pcb2 = (t_pcb*)b;

    // 1. Extraemos la prioridad del PCB 1 de forma segura
    pthread_mutex_lock(&(pcb1->mutex_pcb));
    int prio1 = pcb1->prioridad_actual;
    pthread_mutex_unlock(&(pcb1->mutex_pcb));

    // 2. Extraemos la prioridad del PCB 2 de forma segura
    pthread_mutex_lock(&(pcb2->mutex_pcb));
    int prio2 = pcb2->prioridad_actual;
    pthread_mutex_unlock(&(pcb2->mutex_pcb));

    // 3. Comparamos las copias locales
    return prio1 < prio2; 
}

// Crear mutex
void crear_mutex(char* nombre_mutex, t_kernel_scheduler* ks) 
{
    pthread_mutex_lock(&mutex_lista_mutexes);
    for(int i = 0; i < list_size(lista_mutexes); i++) {
        t_mutex_tp* m = list_get(lista_mutexes, i);
        if(strcmp(m->nombre, nombre_mutex) == 0) {
            log_warning(ks->logger, "El Mutex '%s' ya existe.", nombre_mutex);
            pthread_mutex_unlock(&mutex_lista_mutexes);
            return;
        }
    }

    t_mutex_tp* nuevo_mutex = malloc(sizeof(t_mutex_tp));
    nuevo_mutex->nombre = string_duplicate(nombre_mutex);
    nuevo_mutex->pid_duenio = -1; 
    nuevo_mutex->cola_bloqueados = list_create();
    pthread_mutex_init(&nuevo_mutex->mutex_interno, NULL);

    list_add(lista_mutexes, nuevo_mutex);
    pthread_mutex_unlock(&mutex_lista_mutexes);

    log_info(ks->logger, "## '%s' creado exitosamente.", nombre_mutex);
}

// Tomar un mutex
void tomar_mutex(char* nombre_mutex, t_pcb* pcb_solicitante, t_kernel_scheduler* ks) 
{
    t_mutex_tp* mutex = buscar_mutex_por_nombre(nombre_mutex);
    if (mutex == NULL) return; 

    pthread_mutex_lock(&mutex->mutex_interno);

    // CASO A: LIBRE
    if (mutex->pid_duenio == -1) {
        mutex->pid_duenio = pcb_solicitante->pid;
        pthread_mutex_unlock(&mutex->mutex_interno);

        log_info(ks->logger, "## (%d) Toma el Mutex '%s'", pcb_solicitante->pid, nombre_mutex);
        
        // Vuelve a READY
        pthread_mutex_lock(&pcb_solicitante->mutex_pcb);
        pcb_solicitante->estado = ESTADO_READY; 
        pthread_mutex_unlock(&pcb_solicitante->mutex_pcb);
        
        log_info(ks->logger, "## (%d) Pasa del estado EXEC al estado READY", pcb_solicitante->pid);

        agregar_a_ready(pcb_solicitante, ks);
    } 
    // CASO B: OCUPADO (BLOQUEO)
    else {
        int pid_duenio_actual = mutex->pid_duenio;

        // 1. Encolamos ordenado en el Mutex
        list_add(mutex->cola_bloqueados, pcb_solicitante);

        pthread_mutex_unlock(&mutex->mutex_interno);

        log_info(ks->logger, "## (%d) Bloqueado esperando Mutex '%s' (Dueño: %d)", 
                 pcb_solicitante->pid, nombre_mutex, pid_duenio_actual);
        
        pthread_mutex_lock(&pcb_solicitante->mutex_pcb);
        pcb_solicitante->estado = ESTADO_BLOCK; 
        pthread_mutex_unlock(&pcb_solicitante->mutex_pcb);

        log_info(ks->logger, "## (%d) Pasa del estado EXEC al estado BLOCK", pcb_solicitante->pid);

        // 2. Evaluamos Inversión de Prioridad
        t_pcb* pcb_duenio = buscar_pcb_por_pid(pid_duenio_actual);
        
        if (pcb_duenio != NULL) {
            
            pthread_mutex_lock(&pcb_solicitante->mutex_pcb);
            int prio_solicitante = pcb_solicitante->prioridad_actual;
            pthread_mutex_unlock(&pcb_solicitante->mutex_pcb);

            pthread_mutex_lock(&pcb_duenio->mutex_pcb);
            int prio_duenio = pcb_duenio->prioridad_actual;
            pthread_mutex_unlock(&pcb_duenio->mutex_pcb);
            
            // Si el solicitante tiene MAYOR prioridad (número menor) que el dueño...
            if (prio_solicitante < prio_duenio) {
                aplicar_herencia_prioridad(pcb_duenio, prio_solicitante, ks);
            }
        }
    }
}

void aplicar_herencia_prioridad(t_pcb* pcb_dueno, int nueva_prioridad, t_kernel_scheduler* ks) 
{
    pthread_mutex_lock(&(pcb_dueno->mutex_pcb));
    int vieja_prioridad = pcb_dueno->prioridad_actual;
    int estado_actual = pcb_dueno->estado;
    pcb_dueno->prioridad_actual = nueva_prioridad;
    pthread_mutex_unlock(&(pcb_dueno->mutex_pcb));

    if (vieja_prioridad <= nueva_prioridad) return;

    log_info(ks->logger, "Herencia de Prioridad: PID %d eleva su prioridad de %d a %d", 
             pcb_dueno->pid, vieja_prioridad, nueva_prioridad);

    // Guarda de seguridad: si alguna prioridad está fuera del rango de colas
    // configurado, NO tocamos colas_multinivel (evita corromper el heap).
    if (vieja_prioridad < 0 || vieja_prioridad >= ks->cantidad_colas ||
        nueva_prioridad < 0 || nueva_prioridad >= ks->cantidad_colas) {
        log_error(ks->logger, "## (%d) Prioridad fuera de rango en herencia (vieja=%d, nueva=%d, colas=%d)",
                   pcb_dueno->pid, vieja_prioridad, nueva_prioridad, ks->cantidad_colas);
        return;
    }

    if (estado_actual == ESTADO_READY) {
        
        bool movido_de_cmn = false;

        pthread_mutex_lock(&mutex_colas_multinivel);
        if (!list_is_empty(colas_multinivel[vieja_prioridad])) {
            for (int i = 0; i < list_size(colas_multinivel[vieja_prioridad]); i++) {
                t_pcb* p = list_get(colas_multinivel[vieja_prioridad], i);
                
                if (p->pid == pcb_dueno->pid) {
                    list_remove(colas_multinivel[vieja_prioridad], i);
                    list_add(colas_multinivel[nueva_prioridad], pcb_dueno);
                    movido_de_cmn = true;
                    break;
                }
            }
        }
        pthread_mutex_unlock(&mutex_colas_multinivel);

        if (strcmp(ks->algoritmo_planificador, "CMN") == 0 && ks->queue_preemption) {
            
            pthread_mutex_lock(&mutex_lista_cpu);
            
            for (int i = 0; i < list_size(lista_cpu); i++) {
                t_cpu* cpu_aux = list_get(lista_cpu, i);
                
                if (cpu_aux->pcb_actual != NULL) {
                    
                    pthread_mutex_lock(&(cpu_aux->pcb_actual->mutex_pcb));
                    int prio_corriendo = cpu_aux->pcb_actual->prioridad_actual;
                    pthread_mutex_unlock(&(cpu_aux->pcb_actual->mutex_pcb));

                    if (nueva_prioridad < prio_corriendo) {
                        
                        log_info(ks->logger, "## (%d) Prioridad: %d - Desalojado por cola más prioritaria por el proceso %d con prioridad %d", 
                                 cpu_aux->pcb_actual->pid, prio_corriendo, pcb_dueno->pid, nueva_prioridad);
                        
                        t_paquete* p = crear_paquete(INTERRUPCION);
                        agregar_a_paquete(p, &cpu_aux->pcb_actual->pid, sizeof(int));
                        enviar_paquete(p, cpu_aux->socket);
                        eliminar_paquete(p);
                        
                        break;
                    }
                }
            }
            pthread_mutex_unlock(&mutex_lista_cpu);
        }
    }
}

// Liberar mutex
void liberar_mutex(char* nombre_mutex, t_pcb* pcb_liberador, t_kernel_scheduler* ks) 
{
    t_mutex_tp* mutex = buscar_mutex_por_nombre(nombre_mutex);
    if (mutex == NULL) return;

    pthread_mutex_lock(&mutex->mutex_interno);

    if (mutex->pid_duenio != pcb_liberador->pid) {
        pthread_mutex_unlock(&mutex->mutex_interno);
        return;
    }

    t_pcb* pcb_nuevo_duenio = NULL;
    t_list* espera_restante = NULL;

    if (!list_is_empty(mutex->cola_bloqueados)) {
        pcb_nuevo_duenio = list_remove(mutex->cola_bloqueados, 0);
        mutex->pid_duenio = pcb_nuevo_duenio->pid;
        // Copiamos la cola restante para poder recorrerla después de soltar
        // mutex_interno (evita sostener este lock mientras tomamos pcb->mutex_pcb)
        espera_restante = list_duplicate(mutex->cola_bloqueados);
    } else {
        mutex->pid_duenio = -1; 
    }

    pthread_mutex_unlock(&mutex->mutex_interno);

    log_info(ks->logger, "## (%d) liberó el Mutex '%s'", pcb_liberador->pid, nombre_mutex);

    // 1. RESTAURACIÓN DEL LIBERADOR
    pthread_mutex_lock(&(pcb_liberador->mutex_pcb));
    if (pcb_liberador->prioridad_actual != pcb_liberador->prioridad_original) {
        log_info(ks->logger, "## (%d) Restaurando a su prioridad original: %d", 
                 pcb_liberador->pid, pcb_liberador->prioridad_original);
        pcb_liberador->prioridad_actual = pcb_liberador->prioridad_original;
    }
    pthread_mutex_unlock(&(pcb_liberador->mutex_pcb));

    // 2. DESBLOQUEO DEL SIGUIENTE (si había alguien esperando)
    if (pcb_nuevo_duenio != NULL) {

        pthread_mutex_lock(&(pcb_nuevo_duenio->mutex_pcb));
        int mejor_prioridad_esperando = pcb_nuevo_duenio->prioridad_original;
        int vieja_prio_nuevo_duenio = pcb_nuevo_duenio->prioridad_actual;
        pthread_mutex_unlock(&(pcb_nuevo_duenio->mutex_pcb));

        // Recalculamos herencia contra los que siguen esperando
        for (int i = 0; i < list_size(espera_restante); i++) {
            t_pcb* esperando = list_get(espera_restante, i);

            pthread_mutex_lock(&(esperando->mutex_pcb));
            int prio_esperando = esperando->prioridad_actual;
            pthread_mutex_unlock(&(esperando->mutex_pcb));

            if (prio_esperando < mejor_prioridad_esperando) {
                mejor_prioridad_esperando = prio_esperando;
            }
        }
        list_destroy(espera_restante); // sólo el wrapper: los PCB no son dueños de esta lista

        pthread_mutex_lock(&(pcb_nuevo_duenio->mutex_pcb));
        pcb_nuevo_duenio->prioridad_actual = mejor_prioridad_esperando;
        pthread_mutex_unlock(&(pcb_nuevo_duenio->mutex_pcb));

        if (vieja_prio_nuevo_duenio != mejor_prioridad_esperando) {
             log_info(ks->logger, "## (%d) Cambio de prioridad: %d - %d", 
                     pcb_nuevo_duenio->pid, vieja_prio_nuevo_duenio, mejor_prioridad_esperando);
        }

        log_info(ks->logger, "## (%d) Toma el Mutex '%s'", pcb_nuevo_duenio->pid, nombre_mutex);

        pthread_mutex_lock(&(pcb_nuevo_duenio->mutex_pcb));
        pcb_nuevo_duenio->estado = ESTADO_READY;
        pthread_mutex_unlock(&(pcb_nuevo_duenio->mutex_pcb));

        agregar_a_ready(pcb_nuevo_duenio, ks);
    }

    // 3. EL LIBERADOR VUELVE A READY
    pthread_mutex_lock(&(pcb_liberador->mutex_pcb));
    pcb_liberador->estado = ESTADO_READY;
    pthread_mutex_unlock(&(pcb_liberador->mutex_pcb));

    agregar_a_ready(pcb_liberador, ks);
}

// Buscar IO por tipo
t_interfaz_io* buscar_interfaz_por_tipo(char* tipo) 
{
    t_interfaz_io* io_encontrada = NULL;
    
    pthread_mutex_lock(&mutex_lista_interfaces_io);
    for(int i = 0; i < list_size(lista_interfaces_io); i++) {
        t_interfaz_io* io = list_get(lista_interfaces_io, i);
        if(strcmp(io->tipo, tipo) == 0) {
            io_encontrada = io;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_lista_interfaces_io);
    
    return io_encontrada;
}

// Enviar un proceso a IO
void solicitar_io(char* tipo_interfaz, t_pcb* pcb_solicitante, t_paquete* parametros, t_kernel_scheduler* ks) 
{
    t_interfaz_io* io = buscar_interfaz_por_tipo(tipo_interfaz);
    
    if (io == NULL) {
        log_error(ks->logger, "PID %d pidió I/O a la interfaz '%s' que no existe.", pcb_solicitante->pid, tipo_interfaz);
        eliminar_paquete(parametros); 
        return;
    }

    log_info(ks->logger, "## (%d) - Solicitó syscall: %s", pcb_solicitante->pid, tipo_interfaz);
    log_info(ks->logger, "## (%d) Pasa del estado EXEC al estado BLOCK", pcb_solicitante->pid);

    // 1. Bloqueamos al proceso de forma segura y cambiamos estado
    pthread_mutex_lock(&(pcb_solicitante->mutex_pcb));
    pcb_solicitante->estado = ESTADO_BLOCK; 
    pthread_mutex_unlock(&(pcb_solicitante->mutex_pcb));

    // --- NUEVO: Hilo temporizador para suspensión ---
    t_temporizador_susp_args* targs = malloc(sizeof(t_temporizador_susp_args));
    //targs->pcb = pcb_solicitante;
    targs->pid = pcb_solicitante->pid;
    targs->ks = ks;
    pthread_t hilo_temp;
    pthread_create(&hilo_temp, NULL, temporizador_suspension_block, targs);
    pthread_detach(hilo_temp);
    // ------------------------------------------------

    // 2. Operamos sobre la interfaz de forma segura
    pthread_mutex_lock(&(io->mutex_interfaz));
    list_add(io->cola_bloqueados, pcb_solicitante);

    if (io->ocupado == false) {
        io->ocupado = true;
        
        pthread_mutex_lock(&(pcb_solicitante->mutex_pcb));
        pcb_solicitante->paquete_io = NULL; 
        pthread_mutex_unlock(&(pcb_solicitante->mutex_pcb));

        enviar_paquete(parametros, io->socket_conexion);
        eliminar_paquete(parametros); 
        
    } else {
        pthread_mutex_lock(&(pcb_solicitante->mutex_pcb));
        pcb_solicitante->paquete_io = parametros; 
        pthread_mutex_unlock(&(pcb_solicitante->mutex_pcb));
    }
    
    pthread_mutex_unlock(&(io->mutex_interfaz));
}

// Finalizar de ejecutar un IO y mandar otro (Si hay en cola)
void finalizar_io(t_interfaz_io* io, t_kernel_scheduler* ks) 
{
    t_pcb* pcb_para_desuspender = NULL; // lo resolvemos DESPUÉS de soltar el mutex de la interfaz

    pthread_mutex_lock(&(io->mutex_interfaz));

    if (!list_is_empty(io->cola_bloqueados)) {
        
        // 1. Sacamos al que acaba de terminar (el primero de la fila)
        t_pcb* pcb_terminado = list_remove(io->cola_bloqueados, 0);
        
        // 2. Lo devolvemos a READY o SUSP. READY
        pthread_mutex_lock(&(pcb_terminado->mutex_pcb));
        bool estaba_suspendido = (pcb_terminado->estado == ESTADO_SUSP_BLOCK);
        pcb_terminado->estado = estaba_suspendido ? ESTADO_SUSP_READY : ESTADO_READY;
        pthread_mutex_unlock(&(pcb_terminado->mutex_pcb));

        if (estaba_suspendido) {
            log_info(ks->logger, "## (%d) finalizó IO y pasa a SUSP. READY", pcb_terminado->pid);

            pthread_mutex_lock(&mutex_cola_susp_ready);
            list_add(cola_susp_ready, pcb_terminado);
            pthread_mutex_unlock(&mutex_cola_susp_ready);

            pcb_para_desuspender = pcb_terminado;
        } else {
            log_info(ks->logger, "## (%d) finalizó IO y pasa a READY", pcb_terminado->pid);

            pthread_mutex_lock(&mutex_cola_ready);
            list_add(cola_ready, pcb_terminado);
            pthread_mutex_unlock(&mutex_cola_ready);

            sem_post(&sem_procesos_en_ready);
        }

        // 3. ¿Quedó alguien más esperando en la fila de esta I/O?
        if (!list_is_empty(io->cola_bloqueados)) {
            t_pcb* pcb_siguiente = list_get(io->cola_bloqueados, 0);
            
            pthread_mutex_lock(&(pcb_siguiente->mutex_pcb));
            t_paquete* paquete_a_enviar = pcb_siguiente->paquete_io;
            pcb_siguiente->paquete_io = NULL; 
            pthread_mutex_unlock(&(pcb_siguiente->mutex_pcb));

            if (paquete_a_enviar != NULL) {
                enviar_paquete(paquete_a_enviar, io->socket_conexion);
                eliminar_paquete(paquete_a_enviar); 
            } else {
                log_error(ks->logger, "Error grave: El PID %d estaba en cola de I/O pero no tenía paquete guardado", pcb_siguiente->pid);
            }
        } else {
            io->ocupado = false;
        }
    }
    
    pthread_mutex_unlock(&(io->mutex_interfaz));

    if (pcb_para_desuspender != NULL) {
        intentar_desuspender_procesos(ks);
    }
}


// Lógica para comunicación con el Kernel Memory
void* atender_memory(void* arg)
{
    t_kernel_scheduler* ks = (t_kernel_scheduler*) arg;

    while(1)
    {
        t_list* paquete = recibir_paquete(ks->socket_kernel_memory);

        if (paquete == NULL) {
            log_error(ks->logger, "Se perdió la conexión con Kernel Memory");
            // Acá normalmente no hay vuelta atrás: sin memoria el KS no puede seguir.
            exit(EXIT_FAILURE);
        }

        int codOp = *(int*)list_get(paquete, 0);

        switch(codOp)
        {
            // ---- Notificaciones asincrónicas: Memory las manda por su cuenta ----

            case KM_BSOD:
                {
                    log_error(ks->logger, "## Memoria corrupta detectada");

                    desalojar_todas_las_cpus(ks, "BSOD (memoria corrupta)");
                    finalizar_todos_los_procesos(ks, "BSOD");

                    list_destroy_and_destroy_elements(paquete, free);

                    log_info(ks->logger, "## Kernel Scheduler finaliza su ejecución - Motivo: Blue Screen of Death (BSOD)");
                    exit(EXIT_FAILURE);
                }

            case KM_MEM_DISPO:
                {
                    log_info(ks->logger, "## Kernel Memory notificó más memoria disponible");

                    // No podemos llamar intentar_desuspender_procesos() acá directo:
                    // esa función manda KS_DESUSPENDER_PROCESO y espera la respuesta
                    // a través del mismo mailbox que este hilo (atender_memory) es
                    // el único que puede completar. Si esperáramos acá, este hilo
                    // necesitaría volver a su propio while(1) para leer esa respuesta,
                    // pero estaría trabado esperándola -> se autobloquea para siempre.
                    // Por eso lo resolvemos en un hilo aparte.
                    pthread_t hilo_desuspension;
                    pthread_create(&hilo_desuspension, NULL, hilo_intentar_desuspender, ks);
                    pthread_detach(hilo_desuspension);

                    break;
                }

            default:
            {
                pthread_mutex_lock(&mutex_respuesta_memoria);
                respuesta_memoria_pendiente = paquete; // se la entregamos al que está esperando
                hay_respuesta_memoria = true;
                pthread_cond_signal(&cond_respuesta_memoria);
                pthread_mutex_unlock(&mutex_respuesta_memoria);

                // ojo: en este caso NO destruimos "paquete" acá, lo destruye
                // quien lo consume en enviar_y_esperar_respuesta_memoria()
                continue;
            }
        }

        list_destroy_and_destroy_elements(paquete, free);
    }

    return NULL;
}

// Envía paquete a KM y retorna su respuesta (Usar solo cuando requiera respuesta)
t_list* enviar_y_esperar_respuesta_memoria(t_paquete* paquete, t_kernel_scheduler* ks)
{
    pthread_mutex_lock(&mutex_comunicacion_memory);

    enviar_paquete(paquete, ks->socket_kernel_memory);
    eliminar_paquete(paquete);

    pthread_mutex_lock(&mutex_respuesta_memoria);
    while(!hay_respuesta_memoria) {
        pthread_cond_wait(&cond_respuesta_memoria, &mutex_respuesta_memoria);
    }
    t_list* respuesta = respuesta_memoria_pendiente;
    respuesta_memoria_pendiente = NULL;
    hay_respuesta_memoria = false;
    pthread_mutex_unlock(&mutex_respuesta_memoria);

    pthread_mutex_unlock(&mutex_comunicacion_memory);

    return respuesta;
}

// Hilo de conexión al Kernel Memory
void iniciar_escucha_memoria(t_kernel_scheduler* ks) 
{
    pthread_t hilo_memory;
    
    // pthread_create devuelve 0 si fue exitoso
    if (pthread_create(&hilo_memory, NULL, atender_memory, (void*) ks) != 0) {
        log_error(ks->logger, "Fallo critico: No se pudo crear el hilo de Kernel Memory");
        exit(EXIT_FAILURE); 
    }
    
    pthread_detach(hilo_memory);
    log_info(ks->logger, "Hilo Cartero (Escucha de Kernel Memory) iniciado en background");
}

// Devuelve la ejecución del proceso a la MISMA cpu que hizo la syscall de memoria
void retomar_ejecucion_en_cpu(t_pcb* pcb, t_cpu* cpu, t_kernel_scheduler* ks)
{
    t_paquete* paquete_retomar = crear_paquete(EXEC_PROCESS);
    agregar_a_paquete(paquete_retomar, &pcb->pid, sizeof(int));
    enviar_paquete(paquete_retomar, cpu->socket);
    eliminar_paquete(paquete_retomar);

    log_info(ks->logger, "## (%d) Retoma ejecución en CPU %d tras syscall de memoria",
             pcb->pid, cpu->id_cpu);
}

// Pide a Kernel Memory los bytes de una dirección lógica (para STDOUT)
char* pedir_lectura_memoria(int pid, uint32_t direccion_logica, uint32_t tamanio, t_kernel_scheduler* ks)
{
    t_paquete* pedido = crear_paquete(KM_LECTURA_DATOS);
    agregar_a_paquete(pedido, &pid, sizeof(int));
    agregar_a_paquete(pedido, &direccion_logica, sizeof(uint32_t));
    agregar_a_paquete(pedido, &tamanio, sizeof(uint32_t));

    t_list* respuesta = enviar_y_esperar_respuesta_memoria(pedido, ks);
    int codOp_resp = *(int*)list_get(respuesta, 0);

    if (codOp_resp != KM_RESPONSE_READ) {
        log_error(ks->logger, "## (%d) Error de Kernel Memory al leer para STDOUT", pid);
        list_destroy_and_destroy_elements(respuesta, free);
        return NULL;
    }

    // Asumimos que el 2do elemento del paquete de respuesta son los bytes leídos
    char* origen = (char*)list_get(respuesta, 1);
    char* datos = malloc(tamanio);
    memcpy(datos, origen, tamanio);

    list_destroy_and_destroy_elements(respuesta, free);
    return datos;
}

// Pide a Kernel Memory que escriba bytes en una dirección lógica (para STDIN)
void pedir_escritura_memoria(int pid, uint32_t direccion_logica, uint32_t tamanio, char* datos, t_kernel_scheduler* ks)
{
    t_paquete* pedido = crear_paquete(KM_ESCRITURA_DATOS);
    agregar_a_paquete(pedido, &pid, sizeof(int));
    agregar_a_paquete(pedido, &direccion_logica, sizeof(uint32_t));
    agregar_a_paquete(pedido, &tamanio, sizeof(uint32_t));
    agregar_a_paquete(pedido, datos, tamanio);

    t_list* respuesta = enviar_y_esperar_respuesta_memoria(pedido, ks);
    int codOp_resp = *(int*)list_get(respuesta, 0);

    if (codOp_resp != KM_OK) {
        log_error(ks->logger, "## (%d) Error de Kernel Memory al escribir STDIN", pid);
    }

    list_destroy_and_destroy_elements(respuesta, free);
}

// Interrumpe a toda CPU que tenga un proceso asignado. FALTA ESPERAR RESPUESTA DE KM PARA REEUTILIZAR EN COMPACTACIÓN
void desalojar_todas_las_cpus(t_kernel_scheduler* ks, char* motivo)
{
    pthread_mutex_lock(&mutex_lista_cpu);

    for (int i = 0; i < list_size(lista_cpu); i++) {
        t_cpu* cpu_aux = list_get(lista_cpu, i);

        if (cpu_aux->pcb_actual != NULL) {
            int pid = cpu_aux->pcb_actual->pid;

            t_paquete* p = crear_paquete(INTERRUPCION);
            agregar_a_paquete(p, &pid, sizeof(int));
            enviar_paquete(p, cpu_aux->socket);
            eliminar_paquete(p);

            log_info(ks->logger, "## (%d) - Desalojado por %s", pid, motivo);
        }
    }

    pthread_mutex_unlock(&mutex_lista_cpu);
}

// Marca como EXIT y loguea a TODOS los procesos del sistema.
void finalizar_todos_los_procesos(t_kernel_scheduler* ks, char* motivo)
{
    pthread_mutex_lock(&mutex_lista_procesos_global);

    for (int i = 0; i < list_size(lista_procesos_global); i++) {
        t_pcb* pcb = list_get(lista_procesos_global, i);

        pthread_mutex_lock(&pcb->mutex_pcb);
        pcb->estado = ESTADO_EXIT;
        pthread_mutex_unlock(&pcb->mutex_pcb);

        log_info(ks->logger, "## (%d) finalizó su ejecución con motivo de %s", pcb->pid, motivo);
    }

    pthread_mutex_unlock(&mutex_lista_procesos_global);
}

void* temporizador_suspension_block(void* arg)
{
    t_temporizador_susp_args* args = (t_temporizador_susp_args*) arg;
    //t_pcb* pcb = args->pcb;
    int pid_a_suspender = args->pid;
    t_kernel_scheduler* ks = args->ks;
    free(args);

    usleep(ks->suspension_timeout * 1000);

    t_pcb* pcb = buscar_pcb_por_pid(pid_a_suspender);
    if (pcb == NULL) return NULL;

    pthread_mutex_lock(&pcb->mutex_pcb);
    bool sigue_en_block = (pcb->estado == ESTADO_BLOCK);
    if (sigue_en_block) {
        pcb->estado = ESTADO_SUSP_BLOCK;
        pcb->momento_suspension = time(NULL);
    }
    pthread_mutex_unlock(&pcb->mutex_pcb);

    if (!sigue_en_block) return NULL; 

    log_info(ks->logger, "## (%d) Pasa del estado BLOCK al estado SUSP. BLOCK", pcb->pid);

    t_paquete* p = crear_paquete(KS_SUSPENDER_PROCESO);
    agregar_a_paquete(p, &pcb->pid, sizeof(int));

    t_list* resp = enviar_y_esperar_respuesta_memoria(p, ks);
    int codOp_resp = *(int*)list_get(resp, 0);
    if (codOp_resp != KM_OK) {
        log_error(ks->logger, "## (%d) Kernel Memory no pudo suspender el proceso", pcb->pid);
    }
    list_destroy_and_destroy_elements(resp, free);

    return NULL;
}

pthread_mutex_t mutex_intentar_desuspension = PTHREAD_MUTEX_INITIALIZER;

int comparar_prioridad_desuspension(void* p1, void* p2)
{
    t_pcb* a = (t_pcb*) p1;
    t_pcb* b = (t_pcb*) p2;

    if (a->prioridad_actual != b->prioridad_actual){
        return a->prioridad_actual < b->prioridad_actual; 
    }

    return a->momento_suspension < b->momento_suspension; 
}

void intentar_desuspender_procesos(t_kernel_scheduler* ks)
{
    pthread_mutex_lock(&mutex_intentar_desuspension);

    pthread_mutex_lock(&mutex_cola_susp_ready);

    if (cola_susp_ready == NULL || list_is_empty(cola_susp_ready)) {
        pthread_mutex_unlock(&mutex_cola_susp_ready);
        pthread_mutex_unlock(&mutex_intentar_desuspension);
        return; // no hay nada para des-suspender, no vale la pena seguir
    }

    t_list* candidatos = list_duplicate(cola_susp_ready);
    pthread_mutex_unlock(&mutex_cola_susp_ready);

    list_sort(candidatos, (void*) comparar_prioridad_desuspension);

    for (int i = 0; i < list_size(candidatos); i++) {
        t_pcb* pcb = list_get(candidatos, i);

        pthread_mutex_lock(&pcb->mutex_pcb);
        bool sigue_susp_ready = (pcb->estado == ESTADO_SUSP_READY);
        pthread_mutex_unlock(&pcb->mutex_pcb);
        if (!sigue_susp_ready) continue; 

        t_paquete* p = crear_paquete(KS_DESUSPENDER_PROCESO);
        agregar_a_paquete(p, &pcb->pid, sizeof(int));

        t_list* resp = enviar_y_esperar_respuesta_memoria(p, ks);
        int codOp_resp = *(int*)list_get(resp, 0);
        list_destroy_and_destroy_elements(resp, free);

        if (codOp_resp != KM_OK) {
            log_info(ks->logger, "## (%d) No pudo des-suspenderse (sin espacio suficiente)", pcb->pid);
            continue; 
        }

        pthread_mutex_lock(&mutex_cola_susp_ready);
        list_remove_element(cola_susp_ready, pcb);
        pthread_mutex_unlock(&mutex_cola_susp_ready);

        pthread_mutex_lock(&pcb->mutex_pcb);
        pcb->estado = ESTADO_READY;
        pthread_mutex_unlock(&pcb->mutex_pcb);

        pthread_mutex_lock(&mutex_cola_ready);
        list_add(cola_ready, pcb);
        pthread_mutex_unlock(&mutex_cola_ready);

        log_info(ks->logger, "## (%d) Pasa del estado SUSP. READY al estado READY", pcb->pid);
        sem_post(&sem_procesos_en_ready);
    }

    list_destroy(candidatos);
    pthread_mutex_unlock(&mutex_intentar_desuspension);
}

void desalojar_todas_las_cpus_menos(t_kernel_scheduler* ks, t_cpu* cpu_excluida, char* motivo)
{
    pthread_mutex_lock(&mutex_lista_cpu);

    for (int i = 0; i < list_size(lista_cpu); i++) {
        t_cpu* c = list_get(lista_cpu, i);
        if (c == cpu_excluida) continue;

        if (c->pcb_actual != NULL) {
            int pid = c->pcb_actual->pid;
            t_paquete* p = crear_paquete(INTERRUPCION);
            agregar_a_paquete(p, &pid, sizeof(int));
            enviar_paquete(p, c->socket);
            eliminar_paquete(p);
            log_info(ks->logger, "## (%d) - Desalojado por %s", pid, motivo);
        }
    }

    pthread_mutex_unlock(&mutex_lista_cpu);
}

void ejecutar_compactacion(t_kernel_scheduler* ks, t_pcb* pcb_disparador, int id_segmento, int tamanio, t_cpu* cpu_disparadora)
{
    log_info(ks->logger, "## Inicio de compactación");

    pthread_mutex_lock(&mutex_compactacion);
    compactacion_en_curso = true;
    pthread_mutex_unlock(&mutex_compactacion);

    pthread_mutex_lock(&mutex_lista_cpu);
    int a_desalojar = 0;
    for (int i = 0; i < list_size(lista_cpu); i++) {
        t_cpu* c = list_get(lista_cpu, i);
        if (c != cpu_disparadora && c->pcb_actual != NULL) a_desalojar++;
    }
    pthread_mutex_unlock(&mutex_lista_cpu);

    pthread_mutex_lock(&mutex_compactacion);
    cpus_pendientes_desalojo = a_desalojar;
    pthread_mutex_unlock(&mutex_compactacion);

    desalojar_todas_las_cpus_menos(ks, cpu_disparadora, "compactación");

    pthread_mutex_lock(&mutex_compactacion);
    while (cpus_pendientes_desalojo > 0) {
        pthread_cond_wait(&cond_compactacion, &mutex_compactacion);
    }
    pthread_mutex_unlock(&mutex_compactacion);

    t_paquete* aviso = crear_paquete(KS_CPUS_DESALOJADAS);
    t_list* resp = enviar_y_esperar_respuesta_memoria(aviso, ks);
    list_destroy_and_destroy_elements(resp, free);

    log_info(ks->logger, "## Fin de compactación");

    pthread_mutex_lock(&mutex_compactacion);
    compactacion_en_curso = false;
    pthread_mutex_unlock(&mutex_compactacion);
    pthread_cond_broadcast(&cond_compactacion); 

    t_paquete* reintento = crear_paquete(MEM_ALLOC);
    agregar_a_paquete(reintento, &pcb_disparador->pid, sizeof(int));
    agregar_a_paquete(reintento, &id_segmento, sizeof(int));
    agregar_a_paquete(reintento, &tamanio, sizeof(int));

    t_list* respuesta2 = enviar_y_esperar_respuesta_memoria(reintento, ks);
    int codOp2 = *(int*)list_get(respuesta2, 0);
    list_destroy_and_destroy_elements(respuesta2, free);

    if (codOp2 == KM_OK) {
        retomar_ejecucion_en_cpu(pcb_disparador, cpu_disparadora, ks);
    } else if (codOp2 == KM_COMPACTAR) {
        log_error(ks->logger, "## (%d) Requiere compactar de nuevo tras compactar", pcb_disparador->pid);
        ejecutar_compactacion(ks, pcb_disparador, id_segmento, tamanio, cpu_disparadora);
    } else {
        log_error(ks->logger, "## (%d) No se pudo reservar memoria ni compactando", pcb_disparador->pid);
    }
}

void* hilo_intentar_desuspender(void* arg)
{
    t_kernel_scheduler* ks = (t_kernel_scheduler*) arg;
    intentar_desuspender_procesos(ks);
    return NULL;
}

void destruir_pcb(t_pcb* pcb) 
{
    if (pcb == NULL) return;
    
    // 1. Destruir el mutex de la estructura
    pthread_mutex_destroy(&(pcb->mutex_pcb));
    
    // 2. Liberar el string dinámico del path (Acá estaban los 13 bytes del leak)
    if (pcb->path_script != NULL) {
        free(pcb->path_script);
    }
    
    // 3. Si por algún error el proceso muere reteniendo un paquete IO, lo liberamos
    if (pcb->paquete_io != NULL) {
        eliminar_paquete(pcb->paquete_io);
    }
    
    // 4. Finalmente, liberar la estructura PCB principal
    free(pcb);
}

t_cpu* buscar_cpu_por_socket(int socket) {
    pthread_mutex_lock(&mutex_lista_cpu);
    t_cpu* cpu_buscada = NULL;
    for(int i = 0; i < list_size(lista_cpu); i++) {
        t_cpu* c = list_get(lista_cpu, i);
        if(c->socket == socket) {
            cpu_buscada = c;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_lista_cpu);
    return cpu_buscada;
}
