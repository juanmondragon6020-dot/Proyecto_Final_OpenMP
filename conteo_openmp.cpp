#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <unordered_map>
#include <algorithm>
#include <iomanip>
#include <cstdint>
#include <omp.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
using namespace std;
using Conteo = unordered_map<string, uint64_t>;

int nucleosFisicos() {
#ifdef _WIN32
    DWORD bytes = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &bytes);
    if (!bytes) return 0;
    vector<unsigned char> buffer(bytes);
    if (!GetLogicalProcessorInformationEx(RelationProcessorCore,
        reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer.data()), &bytes)) return 0;
    int nucleos = 0;
    for (DWORD pos = 0; pos < bytes;) {
        auto p = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer.data() + pos);
        if (!p->Size || p->Size > bytes - pos) return 0;
        if (p->Relationship == RelationProcessorCore) ++nucleos;
        pos += p->Size;
    }
    return nucleos;
#else
    return 0;
#endif
}

int main(int argc, char* argv[]) {
    const string ruta = argc > 1 ? argv[1] : "palabras_10240000.txt";
    int nucleos = nucleosFisicos();
    if (nucleos <= 0) {
        cout << "Introduce la cantidad de nucleos fisicos: ";
        if (!(cin >> nucleos) || nucleos <= 0) return 1;
    }
    const int hilos = max(4, nucleos);
    omp_set_dynamic(0);
    omp_set_num_threads(hilos);

    cout << "=== CONTEO PARALELO DE PALABRAS - OPENMP ===\n";
    cout << "Nucleos fisicos: " << nucleos << '\n';
    cout << "Procesadores logicos disponibles para OpenMP: " << omp_get_num_procs() << '\n';
    cout << "Hilos solicitados: " << hilos << '\n';
    ifstream archivo(ruta);
    if (!archivo) { cerr << "No se pudo abrir: " << ruta << '\n'; return 1; }
    vector<string> palabras;
    palabras.reserve(10240000);
    string palabra;
    while (archivo >> palabra) palabras.push_back(palabra);
    if (archivo.bad() || !archivo.eof()) { cerr << "Error de lectura.\n"; return 1; }
    archivo.close();
    if (palabras.size() <= 10000000) {
        cerr << "Advertencia: el archivo no supera 10 millones de palabras.\n";
    }
    cout << "Palabras cargadas: " << palabras.size() << '\n';
    cout << "Procesando...\n";
    int hilosReales = 0;
    const int64_t n = static_cast<int64_t>(palabras.size());

    const double inicio = omp_get_wtime();
    vector<Conteo> locales(hilos);
    Conteo global;
    #pragma omp parallel
    {
        int id = omp_get_thread_num();
        Conteo& local = locales[id];
        #pragma omp single
        hilosReales = omp_get_num_threads();
        #pragma omp for schedule(static)
        for (int64_t i = 0; i < n; ++i) {
            ++local[palabras[i]];
        }
    }
    for (const auto& local : locales) {
        for (const auto& par : local) global[par.first] += par.second;
    }
    const double fin = omp_get_wtime();

    vector<pair<string, uint64_t>> resultados(global.begin(), global.end());
    sort(resultados.begin(), resultados.end());
    uint64_t total = 0;
    cout << '\n' << left << setw(25) << "PALABRA" << "FRECUENCIA\n";
    for (const auto& par : resultados) {
        cout << left << setw(25) << par.first << par.second << '\n';
        total += par.second;
    }
    cout << "\n=== RESUMEN ===\n";
    cout << "Hilos utilizados: " << hilosReales << '\n';
    if (hilosReales != hilos) cerr << "Advertencia: OpenMP no creo todos los hilos solicitados.\n";
    cout << "Palabras diferentes: " << global.size() << '\n';
    cout << "Total contabilizado: " << total << '\n';
    cout << "Verificacion: " << (total == palabras.size() ? "CORRECTA" : "ERROR") << '\n';
    cout << fixed << setprecision(6) << "Tiempo de procesamiento: " << fin - inicio << " segundos\n";
    return total == palabras.size() ? 0 : 1;
}
