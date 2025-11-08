#include <stdio.h>      // Entrada/salida estándar (printf, etc.)
#include <stdlib.h>     // Funciones generales (exit, atoi, etc.)
#include <string.h>     // Manejo de cadenas
#include <unistd.h>     // Funciones POSIX (read, write, close)
#include <arpa/inet.h>  // Librería para sockets (INET)

#define PORT 8080        // Puerto donde escuchará el servidor
#define PAGE_SIZE 256    // Tamaño de cada página de memoria
#define NUM_PAGES 4      // Número total de páginas simuladas

// === Memoria simulada ===
char memory[NUM_PAGES][PAGE_SIZE];  // Arreglo bidimensional que simula las páginas
int valid[NUM_PAGES];               // Arreglo que indica si una página es válida localmente (1) o no (0)

// === Función para mostrar el estado de la memoria del servidor ===
void mostrar_memoria_servidor() {
    printf("\n=== Estado de memoria del SERVIDOR ===\n");
    for (int i = 0; i < NUM_PAGES; i++) {
        printf("Página %d: %s (%s)\n",
               i,
               valid[i] ? memory[i] : "(inválida)",   // Muestra el contenido o indica que está inválida
               valid[i] ? "válida" : "inválida");      // Muestra el estado
    }
    printf("======================================\n\n");
}

int main() {
    int server_fd, new_socket;
    struct sockaddr_in address;
    int opt = 1;
    int addrlen = sizeof(address);
    char buffer[1024] = {0};

    // === Inicializa las páginas con datos ===
    for (int i = 0; i < NUM_PAGES; i++) {
        snprintf(memory[i], PAGE_SIZE, "Contenido inicial de la pagina %d", i);
        valid[i] = 1;  // Al inicio, todas las páginas están válidas y pertenecen al servidor
    }

    // === Crear socket TCP ===
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("Error al crear socket");
        exit(EXIT_FAILURE);
    }

    // === Permite reutilizar el puerto inmediatamente ===
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR | SO_REUSEPORT, &opt, sizeof(opt))) {
        perror("Error en setsockopt");
        exit(EXIT_FAILURE);
    }

    // === Configura la dirección del socket ===
    address.sin_family = AF_INET;        // Tipo IPv4
    address.sin_addr.s_addr = INADDR_ANY; // Escucha en cualquier IP local
    address.sin_port = htons(PORT);      // Convierte el puerto a formato de red

    // === Asocia el socket al puerto ===
    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("Error en bind");
        exit(EXIT_FAILURE);
    }

    // === Escucha conexiones entrantes ===
    if (listen(server_fd, 3) < 0) {
        perror("Error en listen");
        exit(EXIT_FAILURE);
    }

    printf("Servidor (Dueño DSM) esperando conexiones en el puerto %d...\n", PORT);
    mostrar_memoria_servidor();

    // === Acepta una conexión del cliente (proceso 2) ===
    if ((new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t *)&addrlen)) < 0) {
        perror("Error en accept");
        exit(EXIT_FAILURE);
    }

    printf("Cliente DSM conectado.\n");

    // === Bucle principal: procesa solicitudes del cliente ===
    while (1) {
        memset(buffer, 0, sizeof(buffer));         // Limpia el buffer
        int valread = read(new_socket, buffer, sizeof(buffer) - 1); // Lee el mensaje del cliente
        if (valread <= 0)
            break; // Si el cliente se desconecta, sale del bucle

        // === Si el cliente solicita leer una página ===
        if (strncmp(buffer, "GET", 3) == 0) {
            int page = atoi(buffer + 4); // Extrae el número de página
            if (page >= 0 && page < NUM_PAGES) {
                printf("\n[Servidor] Solicitud de lectura de la página %d\n", page);

                valid[page] = 0; // Marca la página como migrada
                printf("[Servidor] La página %d migra al Proceso 2 (lectura)\n", page);

                send(new_socket, memory[page], strlen(memory[page]), 0); // Envía la página al cliente
                printf("[Servidor] Página %d enviada al cliente.\n", page);

                mostrar_memoria_servidor();
            } else {
                char *msg = "ERROR: Página no válida";
                send(new_socket, msg, strlen(msg), 0);
            }
        }

        // === Si el cliente quiere escribir en una página ===
        else if (strncmp(buffer, "WRITE", 5) == 0) {
            int page = atoi(buffer + 6);
            if (page >= 0 && page < NUM_PAGES) {
                printf("\n[Servidor] Solicitud de escritura en la página %d\n", page);
                printf("[Servidor] Invalidando copia local y transfiriendo permiso de escritura.\n");

                valid[page] = 0; // El servidor invalida su copia (ahora el cliente tiene la exclusiva)
                char *ok = "OK_WRITE";
                send(new_socket, ok, strlen(ok), 0);

                mostrar_memoria_servidor();
            } else {
                char *msg = "ERROR: Página no válida";
                send(new_socket, msg, strlen(msg), 0);
            }
        }

        // === Si recibe un mensaje desconocido ===
        else {
            printf("[Servidor] Mensaje desconocido: %s\n", buffer);
        }
    }

    // === Fin del programa ===
    printf("Cliente desconectado. Cerrando servidor.\n");
    close(new_socket);
    close(server_fd);
    return 0;
}
