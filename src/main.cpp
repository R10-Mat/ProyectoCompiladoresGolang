#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

#include "../include/GenCode.h"
#include "../include/Parser.h"
#include "../include/Scanner.h"

namespace fs = std::filesystem;
using namespace std;

// Procesa un archivo individual y guarda los resultados en outputDir
bool compilarArchivo(const fs::path& inputPath, const fs::path& outputDir, const string& suffix) {
    ifstream infile(inputPath);
    if (!infile.is_open()) {
        cerr << "No se pudo abrir el archivo: " << inputPath << endl;
        return false;
    }

    string input, line;
    while (getline(infile, line)) {
        input += line + '\n';
    }
    infile.close();

    ostringstream logOut, logErr;

    // ---- Fase 1: Léxica ----
    Scanner scanner1(input.c_str());
    Scanner scanner2(input.c_str());

    ejecutar_scanner(&scanner1, inputPath.string().c_str());
    logOut << "Fase lexica: OK\n";

    // Mover el volcado de tokens (inputs/inputN_tokens.txt -> outputs/tokens_N.txt)
    fs::path generatedTokens = inputPath.parent_path() / (inputPath.stem().string() + "_tokens.txt");
    if (fs::exists(generatedTokens)) {
        fs::path destTokens = outputDir / ("tokens_" + suffix + ".txt");
        fs::rename(generatedTokens, destTokens);
    }

    // ---- Fase 2: Sintáctica ----
    Parser parser(&scanner2);
    Programa* ast = nullptr;
    try {
        ast = parser.parseProgram();
    } catch (const std::exception& e) {
        logErr << "Fase sintactica: ERROR: " << e.what() << "\n";
        ofstream logFile(outputDir / ("output" + suffix + ".txt"));
        logFile << "=== STDOUT ===\n" << logOut.str() << "\n=== STDERR ===\n" << logErr.str();
        return false;
    }
    logOut << "Fase sintactica: OK\n";

    // ---- Fase 3: Semántica ----
    // Nota: si TypeCheker llama a exit(1) internamente al detectar un error,
    // guardamos el log preliminar antes de invocarlo para no perder el rastro.
    {
        ofstream preLog(outputDir / ("output" + suffix + ".txt"));
        preLog << "=== STDOUT ===\n" << logOut.str() << "\n=== STDERR ===\n(Abortado en fase semantica si no aparece Fase semantica: OK)\n";
    }

    ostringstream asmBuffer;
    GenCode gen(asmBuffer);
    gen.tipos.TypeCheker(ast);
    logOut << "Fase semantica: OK\n";

    // ---- Fase 4: Generación de código x86-64 ----
    gen.generar(ast);

    fs::path asmPath = outputDir / ("output_" + suffix + ".s");
    ofstream asmOut(asmPath);
    if (!asmOut.is_open()) {
        logErr << "No se pudo crear el archivo de salida: " << asmPath << "\n";
        delete ast;
        return false;
    }
    asmOut << asmBuffer.str();
    asmOut.close();
    logOut << "Fase de generacion de codigo: OK\n";

    // Guardar log completo de las 4 fases
    ofstream logFile(outputDir / ("output" + suffix + ".txt"));
    logFile << "=== STDOUT ===\n" << logOut.str() << "\n=== STDERR ===\n" << logErr.str();

    delete ast;
    return true;
}

int main(int argc, const char* argv[]) {
    fs::path outputDir = "outputs";
    fs::create_directories(outputDir);

    // MODO 1: Se pasó un archivo específico por línea de comandos
    if (argc == 2) {
        fs::path inputPath(argv[1]);
        string stem = inputPath.stem().string(); // ej. "input1" -> suffix "1" si empieza con "input"
        string suffix = (stem.rfind("input", 0) == 0 && stem.size() > 5) ? stem.substr(5) : stem;

        cout << "Compilando " << inputPath.filename().string() << "...\n";
        bool ok = compilarArchivo(inputPath, outputDir, suffix);
        cout << (ok ? "Completado. Revisa outputs/\n" : "Error durante la compilacion.\n");
        return ok ? 0 : 1;
    }

    // MODO 2: Sin argumentos -> procesa automáticamente toda la carpeta inputs/
    if (argc == 1) {
        fs::path inputDir = "inputs";
        if (!fs::exists(inputDir) || !fs::is_directory(inputDir)) {
            cerr << "No se encontro el directorio 'inputs/' en el directorio de trabajo actual.\n";
            return 1;
        }

        regex patron(R"(input(\d+)\.txt$)");
        vector<pair<int, fs::path>> archivos;

        for (const auto& entry : fs::directory_iterator(inputDir)) {
            if (!entry.is_regular_file()) continue;
            string fname = entry.path().filename().string();
            smatch match;
            if (regex_match(fname, match, patron)) {
                archivos.emplace_back(stoi(match[1].str()), entry.path());
            }
        }

        sort(archivos.begin(), archivos.end(),
             [](const auto& a, const auto& b) { return a.first < b.first; });

        if (archivos.empty()) {
            cout << "No se encontraron archivos inputN.txt en inputs/\n";
            return 0;
        }

        for (const auto& [idx, filepath] : archivos) {
            cout << "Ejecutando " << filepath.filename().string() << "...\n";
            compilarArchivo(filepath, outputDir, to_string(idx));
        }

        cout << "\nProceso finalizado. Resultados guardados en '" << outputDir.string() << "/'\n";
        return 0;
    }

    cout << "Uso: " << argv[0] << " [archivo_de_entrada.txt]\n";
    return 1;
}