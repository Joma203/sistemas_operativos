#include <stdio.h>      // Entrada/salida estándar (printf, etc.)
#include <stdlib.h>     // Funciones generales (exit, atoi, etc.)
#include <string.h>     // Manejo de cadenas
#include <unistd.h>     // Funciones POSIX (read, write, close)
#include <arpa/inet.h>  // Librería para sockets (INET)

#define PORT 8080        // Puerto donde escucha el servidor
#define PAGE_SIZE 256    // Tamaño de cada página
#define NUM_PAGES 4      // Número total de páginas simuladas

// === Memoria local del cliente ===
char memory[NUM_PAGES][PAGE_SIZE];  // Copias locales de páginas
int valid[NUM_PAGES];               // 1 = página válida localmente, 0 = inválida o no disponible

// === Muestra el estado de la memoria local del cliente ===
void mostrar_memoria_cliente() {
    printf("\n=== Estado de memoria del CLIENTE ===\n");
    for (int i = 0; i < NUM_PAGES; i++) {
        printf("Página %d: %s (%s)\n",
               i,
               valid[i] ? memory[i] : "(vacía)",
               valid[i] ? "válida" : "inválida");
    }
    printf("=====================================\n\n");
}

int main() {
    int sock = 0;
    struct sockaddr_in serv_addr;
    char buffer[1024] = {0};

    // === Inicializa todas las páginas locales como inválidas (no tiene ninguna aún) ===
    for (int i = 0; i < NUM_PAGES; i++) {
        valid[i] = 0;
        strcpy(memory[i], "(sin datos)");
    }

    // === Crea el socket TCP ===
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        printf("Error al crear socket\n");
        return -1;
    }

    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);

    // Convierte dirección IP de texto a binario (localhost)
    if (inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr) <= 0) {
        printf("Dirección inválida o no soportada\n");
        return -1;
    }

    // === Conexión con el servidor ===
    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        printf("Error al conectar con el servidor DSM\n");
        return -1;
    }

    printf("Conectado al Servidor DSM.\n");
    mostrar_memoria_cliente();

    // === Bucle de interacción con el usuario ===
    while (1) {
        int opcion;
        printf("Seleccione una opción:\n");
        printf("1. Leer página\n");
        printf("2. Escribir en página\n");
        printf("3. Ver memoria local\n");
        printf("4. Salir\n> ");
        scanf("%d", &opcion);

        if (opcion == 1) {  // === Lectura de una página ===
            int page;
            printf("Ingrese el número de página a leer (0-%d): ", NUM_PAGES - 1);
            scanf("%d", &page);

            if (page < 0 || page >= NUM_PAGES) {
                printf("Página no válida.\n");
                continue;
            }

            // Si no tiene la página, la solicita al servidor
            if (!valid[page]) {
                char request[32];
                snprintf(request, sizeof(request), "GET %d", page);
                send(sock, request, strlen(request), 0);
                printf("[Cliente] Solicitando la página %d al servidor...\n", page);

                memset(buffer, 0, sizeof(buffer));
                read(sock, buffer, sizeof(buffer));

                // Guarda la página recibida y marca como válida
                strncpy(memory[page], buffer, PAGE_SIZE);
                valid[page] = 1;

                printf("[Cliente] Página %d recibida: %s\n", page, buffer);
            } else {
                printf("[Cliente] Página %d ya está disponible localmente: %s\n", page, memory[page]);
            }

        } else if (opcion == 2) {  // === Escritura en una página ===
            int page;
            printf("Ingrese el número de página a escribir (0-%d): ", NUM_PAGES - 1);
            scanf("%d", &page);
            getchar(); // Limpia el salto de línea

            if (page < 0 || page >= NUM_PAGES) {
                printf("Página no válida.\n");
                continue;
            }

            // Solicita permiso exclusivo para escritura al servidor
            char request[32];
            snprintf(request, sizeof(request), "WRITE %d", page);
            send(sock, request, strlen(request), 0);

            memset(buffer, 0, sizeof(buffer));
            read(sock, buffer, sizeof(buffer));

            if (strncmp(buffer, "OK_WRITE", 8) == 0) {
                printf("[Cliente] Permiso de escritura concedido para la página %d.\n", page);
                printf("Ingrese el nuevo contenido: ");
                fgets(memory[page], PAGE_SIZE, stdin);
                memory[page][strcspn(memory[page], "\n")] = 0; // Elimina salto de línea

                valid[page] = 1; // Ahora el cliente tiene la copia válida y exclusiva
                printf("[Cliente] Página %d actualizada localmente.\n", page);
            } else {
                printf("[Cliente] Error al solicitar escritura: %s\n", buffer);
            }

        } else if (opcion == 3) {  // === Mostrar la memoria local ===
            mostrar_memoria_cliente();

        } else if (opcion == 4) {  // === Salir ===
            printf("Desconectando del servidor...\n");
            break;

        } else {
            printf("Opción no válida.\n");
        }
    }

    // === Cierra el socket y finaliza ===
    close(sock);
    return 0;
}
