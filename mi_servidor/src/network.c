#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock2.h>
#include "config_server.h"
#include "sqlite3.h"
#include "database.h"
#include "auth.h"
#include "network.h"

// Descriptor global estático para el control del socket principal
static SOCKET socket_servidor = INVALID_SOCKET;

/* ===============================================================================
 * FUNCIÓN AUXILIAR (CALLBACK): TRANSMISIÓN DE FILAS HACIA LA RED
 * ===============================================================================
 * Se dispara por cada registro encontrado en database.c. Empaqueta el alumno 
 * actual y lo inyecta directamente al flujo de red del cliente.
 */
static void enviar_estudiante_callback(int id, const char *nombre, int edad, const char *curso, const char *turno, void *contexto_red) {
    SOCKET socket_cliente = *(SOCKET *)contexto_red;
    PacketRed paquete_fila;
    
    memset(&paquete_fila, 0, sizeof(PacketRed));
    paquete_fila.tipo_operacion = OP_LEER_ESTUDIANTES;
    paquete_fila.estado = ESTADO_EXITO;
    paquete_fila.id_estudiante = id;
    paquete_fila.edad = edad;
    paquete_fila.asistencia = 0; // Valor de relleno para mantener compatibilidad binaria
    
    // Copia defensiva limitada por la macro para evitar desbordamientos
    strncpy(paquete_fila.nombre_estudiante, nombre, MAX_NOMBRE_ALUMNO - 1);
    paquete_fila.nombre_estudiante[MAX_NOMBRE_ALUMNO - 1] = '\0';

    if (curso) strncpy(paquete_fila.curso, curso, 29);
    if (turno) strncpy(paquete_fila.turno, turno, 19);
    
    send(socket_cliente, (const char *)&paquete_fila, sizeof(PacketRed), 0);
}

/* ===============================================================================
 * 1. INICIALIZACIÓN DE LA INFRAESTRUCTURA DE RED
 * ===============================================================================
 */
int red_inicializar_servidor() {
    WSADATA wsa;
    struct sockaddr_in servidor;
    int opcion_reuso = 1;

    // 1. Inicializar el subsistema Winsock de Windows
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        return ESTADO_ERROR;
    }

    // 2. Crear el socket de escucha TCP orientado a flujos (SOCK_STREAM)
    socket_servidor = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_servidor == INVALID_SOCKET) {
        WSACleanup();
        return ESTADO_ERROR;
    }

    // ACTIVACIÓN DE REUSO: Permite reiniciar el servidor sin esperar a que el SO libere el puerto
    setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR, (const char*)&opcion_reuso, sizeof(opcion_reuso));

    // 3. Configurar los parámetros de enlace del hardware de red
    servidor.sin_family = AF_INET;
    servidor.sin_addr.s_addr = INADDR_ANY; // Escuchar en cualquier interfaz activa
    servidor.sin_port = htons(PUERTO_SERVIDOR);

    // 4. Vincular el socket al puerto físico especificado
    if (bind(socket_servidor, (struct sockaddr *)&servidor, sizeof(servidor)) == SOCKET_ERROR) {
        closesocket(socket_servidor);
        WSACleanup();
        return ESTADO_ERROR;
    }

    // 5. Establecer la cola de espera para peticiones simultáneas
    if (listen(socket_servidor, MAX_CONEXIONES_COLA) == SOCKET_ERROR) {
        closesocket(socket_servidor);
        WSACleanup();
        return ESTADO_ERROR;
    }

    return ESTADO_EXITO;
}

/* ===============================================================================
 * 2. BUCLE DE ESCUCHA CENTRAL
 * ===============================================================================
 */
void red_escuchar_conexiones(sqlite3 *db) {
    struct sockaddr_in cliente;
    int c_len = sizeof(struct sockaddr_in);
    SOCKET socket_cliente;

    // Ciclo infinito del demonio de red
    while (1) {
        // Bloquea el hilo hasta que un cliente remoto inicie un apretón de manos (Handshake)
        socket_cliente = accept(socket_servidor, (struct sockaddr *)&cliente, &c_len);
        if (socket_cliente != INVALID_SOCKET) {
            printf("[INFO] Cliente conectado desde %s\n", inet_ntoa(cliente.sin_addr));
            
            // Asignar memoria para los argumentos del hilo (se libera dentro del hilo)
            ThreadArgs *args = (ThreadArgs *)malloc(sizeof(ThreadArgs));
            if (args != NULL) {
                args->socket_cliente = socket_cliente;
                // Despachar el cliente a un hilo independiente y continuar escuchando
                CreateThread(NULL, 0, red_manejar_cliente, args, 0, NULL);
            }
        }
    }
}

/* ===============================================================================
 * 3. DESPACHADOR DE PROTOCOLO DE APLICACIÓN (DISPATCHER)
 * ===============================================================================
 */
DWORD WINAPI red_manejar_cliente(LPVOID lpParam) {
    ThreadArgs *args = (ThreadArgs *)lpParam;
    SOCKET socket_cliente = args->socket_cliente;
    sqlite3 *db = NULL;
    PacketRed paquete;
    int bytes_recibidos;
    int total_leido;

    // Cada hilo abre su propia conexión a la base de datos para máxima concurrencia
    if (db_inicializar_sistema(&db) != ESTADO_EXITO) {
        closesocket(socket_cliente);
        free(args);
        return 1;
    }

    // Mantiene la sesión viva mientras el cliente envíe estructuras completas
    while (1) {
        memset(&paquete, 0, sizeof(PacketRed));
        total_leido = 0;

        // BUCLE DE INTEGRIDAD: Asegura que se reciban los 230 bytes exactos de la estructura
        while (total_leido < sizeof(PacketRed)) {
            bytes_recibidos = recv(socket_cliente, (char *)&paquete + total_leido, sizeof(PacketRed) - total_leido, 0);
            
            if (bytes_recibidos <= 0) {
                // Si hay desconexión o error, cerramos la sesión del cliente
                printf("[INFO] Cliente desconectado.\n");
                db_cerrar_sistema(db);
                closesocket(socket_cliente);
                free(args);
                return 0;
            }
            total_leido += bytes_recibidos;
        }
        
        // Si hay error en el canal o desconexión física (0 bytes), cerrar sesión
        if (bytes_recibidos <= 0) {
            break;
        }

        // Enrutamiento operativo según el OPCODE recibido
        switch (paquete.tipo_operacion) {
            
            case OP_LOGIN:
                paquete.estado = auth_verificar_credenciales(paquete.usuario, paquete.password);
                send(socket_cliente, (const char *)&paquete, sizeof(PacketRed), 0);
                break;

            case OP_CREAR_ESTUDIANTE:
                paquete.estado = db_insertar_estudiante(db, 
                                    paquete.nombre_estudiante, 
                                    paquete.edad, 
                                    paquete.curso, 
                                    paquete.turno);
                send(socket_cliente, (const char *)&paquete, sizeof(PacketRed), 0);
                break;

            case OP_LEER_ESTUDIANTES:
                // Invoca la extracción. El callback transmitirá fila por fila
                db_listar_estudiantes(db, enviar_estudiante_callback, &socket_cliente);
                
                // Enviar un paquete centinela final para avisar al cliente que la lista terminó
                memset(&paquete, 0, sizeof(PacketRed));
                paquete.tipo_operacion = OP_LEER_ESTUDIANTES;
                paquete.estado = ESTADO_EXITO;
                paquete.id_estudiante = -1; // Indicador lógico de fin de transmisión (EOF de red)
                send(socket_cliente, (const char *)&paquete, sizeof(PacketRed), 0);
                break;

            case OP_EDITAR_ESTUDIANTE:
                paquete.estado = db_editar_estudiante(db, 
                                    paquete.id_estudiante, 
                                    paquete.nombre_estudiante, 
                                    paquete.edad, 
                                    paquete.curso, 
                                    paquete.turno);
                send(socket_cliente, (const char *)&paquete, sizeof(PacketRed), 0);
                break;

            case OP_BORRAR_ESTUDIANTE:
                paquete.estado = db_borrar_estudiante(db, paquete.id_estudiante);
                send(socket_cliente, (const char *)&paquete, sizeof(PacketRed), 0);
                break;

            default:
                // Manejo defensivo ante paquetes corruptos o códigos inválidos
                paquete.estado = ESTADO_ERROR;
                send(socket_cliente, (const char *)&paquete, sizeof(PacketRed), 0);
                break;
        }
    }

    // Clausura del descriptor de sesión al romper el bucle
    db_cerrar_sistema(db);
    closesocket(socket_cliente);
    free(args);
    return 0;
}

/* ===============================================================================
 * 4. DESMONTAJE SEGURO DE RED
 * ===============================================================================
 */
void red_limpiar_sistema() {
    if (socket_servidor != INVALID_SOCKET) {
        closesocket(socket_servidor);
        socket_servidor = INVALID_SOCKET;
    }
    // Liberar los recursos de red asignados por el sistema operativo
    WSACleanup();
}