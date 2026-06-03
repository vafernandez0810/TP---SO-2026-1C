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
    return ks;
}

void verificar_kernel_scheduler(t_kernel_scheduler* ks)
{
    log_info(ks->logger, "Kernel Scheduler Iniciado Correctamente");
    log_info(ks->logger, "Nivel de lof: %s", ks->log_level);
    log_info(ks->logger, "Puerto de Escucha: %s", ks->puerto_escucha);
    log_info(ks->logger, "Puerto de Kernel Memory: %s", ks->puerto_kernel_memory);
    log_info(ks->logger, "IP Kernel Memory: %s", ks->ip_kernel_memory);
    log_info(ks->logger, "Algoritmo de Planificación: %s", ks->algoritmo_planificador);
    log_info(ks->logger, "Quantum en milisegundos: %i", ks->quantum);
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

    t_cpu* nuevo_cpu = NULL;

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
            case CPU_ID:
            {   
                int id_recibido = *(int*)list_get(paquete, 1);
               
                nuevo_cpu = registrar_nueva_cpu(socket_cliente, id_recibido);

                pthread_mutex_lock(&mutex_lista_cpu);
                list_add(lista_cpu, nuevo_cpu);
                pthread_mutex_unlock(&mutex_lista_cpu);
            
                sem_post(&sem_cpu_libre);
                
                log_info(ks->logger, "CPU %d registrada y lista para trabajar", nuevo_cpu->id_cpu);
                break;
            }

            case INIT_PROC:
            {
                char* path_script = list_get(paquete, 1);
                int prioridad = *(int*)list_get(paquete, 2);

                crear_proceso_nuevo(path_script, prioridad, ks);

                break;
            }

            case EXIT_PROCESS:
            {
                t_pcb* pcb_terminado = nuevo_cpu->pcb_actual;

                if (pcb_terminado == NULL) {
                    log_error(ks->logger, "Llegó un EXIT pero la CPU no tenía proceso asignado");
                    break;
                }

                pthread_mutex_lock(&mutex_cola_exit);
                pcb_terminado->estado = ESTADO_EXIT;
                list_add(cola_exit, pcb_terminado);
                pthread_mutex_unlock(&mutex_cola_exit);

                
                log_info(ks->logger, "## (%d) Pasa del estado EXEC al estado EXIT", pcb_terminado->pid);


                pthread_mutex_lock(&mutex_lista_cpu);
                nuevo_cpu->pcb_actual = NULL;
                pthread_mutex_unlock(&mutex_lista_cpu);
                sem_post(&sem_cpu_libre);

                // --- PENDIENTE PARA EL FUTURO ---
                // Acá es donde le vas a mandar un paquete a Kernel Memory 
                // para decirle "Che, liberá las estructuras del PID X que ya terminó".
                // --------------------------------
                break;
            }

            case KM_DESALOJO_QUANTUM:
            {
                
                t_pcb* pcb_desalojado = nuevo_cpu->pcb_actual;

                if (pcb_desalojado == NULL) {
                    log_error(ks->logger, "Llegó un desalojo pero la CPU %d no tenía proceso", nuevo_cpu->id_cpu);
                    break;
                }

                pthread_mutex_lock(&mutex_lista_cpu);
                pthread_mutex_lock(&mutex_cola_ready);

                nuevo_cpu->pcb_actual = NULL;
                pcb_desalojado->estado = ESTADO_READY;
                list_add(cola_ready, pcb_desalojado); 

                pthread_mutex_unlock(&mutex_cola_ready);
                pthread_mutex_unlock(&mutex_lista_cpu);

                log_info(ks->logger, "## (%d) - Desalojado por fin de quantum", nuevo_cpu->id_cpu);
                log_info(ks->logger, "## (%d) Pasa del estado EXEC al estado READY", pcb_desalojado->pid);

               
                sem_post(&sem_cpu_libre);           
                sem_post(&sem_procesos_en_ready);  

                break;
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
    nuevo_pcb->prioridad            = prioridad_inicial;
    nuevo_pcb->prioridad_dinamica   = prioridad_inicial; 
    nuevo_pcb->socket_cpu           = -1; 
    nuevo_pcb->recurso_esperado     = NULL; 
    nuevo_pcb->tiempo_ingreso_block = 0;
    nuevo_pcb->path_script          = path_script;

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

        pthread_mutex_lock(&mutex_comunicacion_memory);

        t_paquete* paquete = crear_paquete(KS_CREAR_PROCESO); // FALTA: PONERLE OTRO NOMBRE AL CODOP

        int pid = pcb_a_planificar->pid;
        char* path = pcb_a_planificar->path_script; 
        agregar_a_paquete(paquete, &pid, sizeof(int)); 
        agregar_a_paquete(paquete, path, strlen(path) + 1); 
        enviar_paquete(paquete, ks->socket_kernel_memory);
        eliminar_paquete(paquete);

        t_list* respuesta = recibir_paquete(ks->socket_kernel_memory);
        
        int codOp = *(int*)list_get(respuesta, 0); 


        if(codOp != KM_CONTEXT_OK){ 
            // FALTA: DECIDIR QUE HACE SI NO FUNCA  
        }

        pthread_mutex_unlock(&mutex_comunicacion_memory);

        pthread_mutex_lock(&mutex_cola_ready);

        pcb_a_planificar->estado = ESTADO_READY;
        list_add(cola_ready, pcb_a_planificar);
        pthread_mutex_unlock(&mutex_cola_ready);

        sem_post(&sem_procesos_en_ready);

        log_info(ks->logger, "## (%d) Pasa del estado NEW al estado READY", pcb_a_planificar->pid);
        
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

        sem_wait(&sem_procesos_en_ready);
        sem_wait(&sem_cpu_libre);
        
        t_pcb* pcb_a_ejecutar = NULL;

        if(strcmp(ks->algoritmo_planificador, "FIFO") == 0) 
        {
            pcb_a_ejecutar = obtener_siguiente_pcb_fifo(cola_ready, &mutex_cola_ready);
        }
        else if(strcmp(ks->algoritmo_planificador, "RR") == 0) 
        {
            pcb_a_ejecutar = obtener_siguiente_pcb_fifo(cola_ready, &mutex_cola_ready);
        }
        else 
        {
            log_error(ks->logger, "Algoritmo de planificación desconocido");
            continue;
        }

        
        if (pcb_a_ejecutar != NULL) 
        {
            t_cpu* cpu_asignada = despachar_pcb_a_cpu(pcb_a_ejecutar, ks);
            
            if(strcmp(ks->algoritmo_planificador, "RR") == 0) 
            {
                iniciar_hilo_quantum(pcb_a_ejecutar, cpu_asignada, ks);
            }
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

    sem_post(&sem_procesos_en_new);

    
    log_info(ks->logger, "## (%i) Se crea el proceso - Estado: NEW", nueva_pcb->pid);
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
        cpu_elegida->pcb_actual = pcb_a_ejecutar;
        pcb_a_ejecutar->estado = ESTADO_EXEC;
        pcb_a_ejecutar->socket_cpu = cpu_elegida->socket;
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
        log_info(args->ks->logger, "Fin de Quantum para PID %d. Desalojando CPU %d...", 
                 args->pid_a_controlar, args->cpu_asignada->id_cpu);
        
        t_paquete* paq_interrupcion = crear_paquete(INTERRUPCION_FIN_QUANTUM); 
        enviar_paquete(paq_interrupcion, args->cpu_asignada->socket);
        eliminar_paquete(paq_interrupcion);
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

