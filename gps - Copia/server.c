#include <microhttpd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <cjson/cJSON.h>

#define PORT 5000
#define MAX_ROTAS 100
#define MAX_PONTOS 10000

typedef struct {
    double lat;
    double lon;
} Ponto;

typedef struct {
    int id;
    char inicio[50];
    char fim[50];
    int ativa;
    double distancia;
    char cor[10];
    Ponto pontos[MAX_PONTOS];
    int total_pontos;
} Rota;

Rota rotas[MAX_ROTAS];
int total_rotas = 0;
Rota *rota_ativa = NULL;

/* ================= UTIL ================= */

double calcular_distancia(double lat1, double lon1, double lat2, double lon2) {
    double R = 6371.0;
    double dlat = (lat2 - lat1) * M_PI / 180.0;
    double dlon = (lon2 - lon1) * M_PI / 180.0;

    double a = sin(dlat/2)*sin(dlat/2) +
               cos(lat1*M_PI/180.0)*cos(lat2*M_PI/180.0)*
               sin(dlon/2)*sin(dlon/2);

    double c = 2 * atan2(sqrt(a), sqrt(1-a));
    return R * c;
}

void iniciar_rota() {
    if (total_rotas >= MAX_ROTAS) return;

    Rota *r = &rotas[total_rotas];
    r->id = total_rotas + 1;

    time_t t = time(NULL);
    strftime(r->inicio, 50, "%Y-%m-%d %H:%M:%S", localtime(&t));

    r->fim[0] = '\0';
    r->ativa = 1;
    r->distancia = 0;
    r->total_pontos = 0;

    rota_ativa = r;
    total_rotas++;
}

void finalizar_rota() {
    if (rota_ativa) {
        time_t t = time(NULL);
        strftime(rota_ativa->fim, 50, "%Y-%m-%d %H:%M:%S", localtime(&t));
        rota_ativa->ativa = 0;
        rota_ativa = NULL;
    }
}

void adicionar_ponto(double lat, double lon) {
    if (!rota_ativa) return;

    Rota *r = rota_ativa;

    if (r->total_pontos > 0) {
        Ponto ultimo = r->pontos[r->total_pontos - 1];
        r->distancia += calcular_distancia(
            ultimo.lat, ultimo.lon, lat, lon);
    }

    r->pontos[r->total_pontos].lat = lat;
    r->pontos[r->total_pontos].lon = lon;
    r->total_pontos++;
}

char* gerar_json_pontos() {
    cJSON *root = cJSON_CreateArray();

    if (rota_ativa) {
        for (int i = 0; i < rota_ativa->total_pontos; i++) {
            cJSON *p = cJSON_CreateArray();
            cJSON_AddItemToArray(p,
                cJSON_CreateNumber(rota_ativa->pontos[i].lat));
            cJSON_AddItemToArray(p,
                cJSON_CreateNumber(rota_ativa->pontos[i].lon));
            cJSON_AddItemToArray(root, p);
        }
    }

    char *json = cJSON_Print(root);
    cJSON_Delete(root);
    return json;
}

/* ================= LER HTML ================= */

char* ler_arquivo(const char *caminho) {
    FILE *file = fopen(caminho, "rb");
    if (!file) return NULL;

    fseek(file, 0, SEEK_END);
    long tamanho = ftell(file);
    rewind(file);

    char *buffer = malloc(tamanho + 1);
    fread(buffer, 1, tamanho, file);
    buffer[tamanho] = '\0';

    fclose(file);
    return buffer;
}

/* ================= HANDLER ================= */

static enum MHD_Result responder(void *cls,
                                  struct MHD_Connection *connection,
                                  const char *url,
                                  const char *method,
                                  const char *version,
                                  const char *upload_data,
                                  size_t *upload_data_size,
                                  void **con_cls)
{
    /* ===== FAVICON ===== */
    if (strcmp(url, "/favicon.ico") == 0) {
        struct MHD_Response *response =
            MHD_create_response_from_buffer(0, "", MHD_RESPMEM_PERSISTENT);
        return MHD_queue_response(connection, 204, response);
    }

    /* ===== HTML ===== */
    if (strcmp(url, "/") == 0) {
        char *html = ler_arquivo("templates/index.html");
        if (!html) {
            const char *erro = "Erro ao carregar HTML";
            struct MHD_Response *response =
                MHD_create_response_from_buffer(strlen(erro),
                                                (void*)erro,
                                                MHD_RESPMEM_PERSISTENT);
            return MHD_queue_response(connection, 500, response);
        }

        struct MHD_Response *response =
            MHD_create_response_from_buffer(strlen(html),
                                            html,
                                            MHD_RESPMEM_MUST_FREE);

        MHD_add_response_header(response, "Content-Type", "text/html");
        MHD_add_response_header(response,
            "Content-Security-Policy",
            "default-src * 'unsafe-inline' 'unsafe-eval' data: blob:;");

        return MHD_queue_response(connection, 200, response);
    }

    /* ===== INICIAR ROTA ===== */
    if (strcmp(url, "/iniciar_rota") == 0) {
        iniciar_rota();
        struct MHD_Response *response =
            MHD_create_response_from_buffer(strlen("OK"),
                                            "OK",
                                            MHD_RESPMEM_PERSISTENT);
        return MHD_queue_response(connection, 200, response);
    }

    /* ===== FINALIZAR ROTA ===== */
    if (strcmp(url, "/finalizar_rota") == 0) {
        finalizar_rota();
        struct MHD_Response *response =
            MHD_create_response_from_buffer(strlen("OK"),
                                            "OK",
                                            MHD_RESPMEM_PERSISTENT);
        return MHD_queue_response(connection, 200, response);
    }

    /* ===== RECEBER GPS ===== */
    if (strcmp(url, "/gps") == 0 && strcmp(method, "POST") == 0) {

        if (*upload_data_size != 0) {

            cJSON *json = cJSON_Parse(upload_data);

            if (json) {
                cJSON *lat_item =
                    cJSON_GetObjectItem(json, "latitude");
                cJSON *lon_item =
                    cJSON_GetObjectItem(json, "longitude");

                if (lat_item && lon_item) {
                    adicionar_ponto(
                        lat_item->valuedouble,
                        lon_item->valuedouble);
                }

                cJSON_Delete(json);
            }

            *upload_data_size = 0;
            return MHD_YES;
        }

        struct MHD_Response *response =
            MHD_create_response_from_buffer(strlen("OK"),
                                            "OK",
                                            MHD_RESPMEM_PERSISTENT);
        return MHD_queue_response(connection, 200, response);
    }

    /* ===== ENVIAR ROTA ATUAL ===== */
    if (strcmp(url, "/rota") == 0) {
        char *json = gerar_json_pontos();

        struct MHD_Response *response =
            MHD_create_response_from_buffer(strlen(json),
                                            json,
                                            MHD_RESPMEM_MUST_FREE);

        MHD_add_response_header(response,
                                "Content-Type",
                                "application/json");

        return MHD_queue_response(connection, 200, response);
    }

    /* ===== 404 ===== */
    const char *notfound = "Not Found";
    struct MHD_Response *response =
        MHD_create_response_from_buffer(strlen(notfound),
                                        (void*)notfound,
                                        MHD_RESPMEM_PERSISTENT);
    return MHD_queue_response(connection, 404, response);
}

/* ================= MAIN ================= */

int main() {

    struct MHD_Daemon *daemon;

    daemon = MHD_start_daemon(
        MHD_USE_SELECT_INTERNALLY,
        PORT,
        NULL, NULL,
        &responder, NULL,
        MHD_OPTION_END);

    if (!daemon) return 1;

    printf("Servidor rodando na porta %d...\n", PORT);
    getchar();

    MHD_stop_daemon(daemon);
    return 0;
}
