#define NOMINMAX
#define _WIN32_WINNT 0x0601  // Windows 7+ para garantir MOD_NOREPEAT
#include <windows.h>
#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <thread>
#include <atomic>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <exception>

// Estrutura para configurações
struct Config {
    // General
    UINT toggleKey = 0x70;      // F1
    UINT increaseKey = 0x21;    // PgUp
    UINT decreaseKey = 0x22;    // PgDn
    UINT exitKey = 0x2D;        // Insert

    // Recoil
    int initialStrength = 4;
    int maxStrength = 12;
    int acceleration = 1;
    int randomness = 2;
    int minDelay = 5;
    int maxDelay = 10;
    bool useProgression = true;
    
    // Humanização avançada
    int humanizationFactor = 3;        // Fator de humanização (respiração)
    int patternVariation = 2;          // Variação de padrão
    bool useRandomPauses = false;      // Pausas aleatórias DESATIVADAS por padrão
    int minPauseDuration = 1;          // Pausa mínima (ms)
    int maxPauseDuration = 5;          // Pausa máxima (ms)
    int movementSmoothing = 2;         // Suavização de movimento
    
    // NOVO: Controle de sensibilidade X (tremidas naturais)
    bool useXJitter = true;            // Ativar micro-tremidas no eixo X
    int xJitterIntensity = 1;          // Intensidade: 0=desligado, 1=sutil, 2=moderado, 3=forte
    int xJitterFrequency = 70;         // Frequência em ms (quanto menor, mais frequente)
};

// IDs para hotkeys
#define ID_HK_TOGGLE    1
#define ID_HK_INCREASE  2
#define ID_HK_DECREASE  3
#define ID_HK_EXIT      4
#define ID_HK_XJITTER   5  // Nova hotkey para alternar X Jitter

// Variáveis globais
Config g_config;
std::atomic<bool> g_active{false};
std::atomic<int> g_currentStrength{0};
std::atomic<bool> g_running{true};
std::atomic<bool> g_xJitterActive{true}; // Estado atual do X Jitter

// ========== DECLARAÇÕES DAS FUNÇÕES ==========
void ShowStatus();
void ShowMainMenu();
void ShowMessage(const std::string& msg);
void ClearScreen();
void ShowWelcome();
bool LoadConfig(const std::string& filename);
bool SaveConfig(const std::string& filename);
bool RegisterHotkeys();
void RecoilThread();
void LogEvent(const std::string& event);
std::string GetCurrentTimeString();
int ApplyXJitter(int baseDx, int shotCount, DWORD& lastJitterTime); // CORRIGIDO: passagem por referência

// ========== IMPLEMENTAÇÃO DAS FUNÇÕES ==========

std::string GetCurrentTimeString() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    char buffer[100];
    sprintf_s(buffer, sizeof(buffer), "[%02d:%02d:%02d.%03d]", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    return std::string(buffer);
}

void LogEvent(const std::string& event) {
    std::ofstream log("recoil_log.txt", std::ios::app);
    if (log.is_open()) {
        log << GetCurrentTimeString() << " " << event << std::endl;
    }
}

void ClearScreen() {
    system("cls");
}

void ShowStatus() {
    std::cout << "\n📊 STATUS: ";
    if (g_active) {
        std::cout << "✅ ATIVO";
        
        int strengthPercent = (g_currentStrength.load() * 100) / (std::max)(g_config.maxStrength, 1);
        std::string progressBar = "[";
        for (int i = 0; i < 20; i++) {
            if (i < strengthPercent / 5) progressBar += "█";
            else progressBar += "░";
        }
        progressBar += "]";
        
        std::cout << " - Força: " << progressBar << " " << strengthPercent << "%";
    } else {
        std::cout << "⏸️  DESLIGADO";
    }
    std::cout << "                         \n";
    
    // Status do X Jitter
    std::cout << "🎯 X-Jitter: " << (g_xJitterActive ? "ATIVADO (" : "DESATIVADO (");
    if (g_xJitterActive) {
        const char* level = g_config.xJitterIntensity == 1 ? "Sutil" : 
                           (g_config.xJitterIntensity == 2 ? "Moderado" : "Forte");
        std::cout << level << ")";
    } else {
        std::cout << "Off)";
    }
    std::cout << "\n";
    std::cout << "==========================================\n";
}

void ShowHeader() {
    std::cout << "==========================================\n";
    std::cout << "   CONTROLE DE RECUO - AJUDA RAPIDA\n";
    std::cout << "==========================================\n";
}

void ShowMainMenu() {
    ClearScreen();
    ShowHeader();
    
    std::cout << "\n📋 COMANDOS:\n";
    std::cout << "------------------------------------------\n";
    std::cout << " [F1]      Liga/Desliga o controle\n";
    std::cout << " [PgUp]    Aumenta força da puxada\n";
    std::cout << " [PgDn]    Diminui força da puxada\n";
    std::cout << " [Home]    Alterna X-Jitter (tremidas X)\n";
    std::cout << " [Insert]  Fecha o programa\n";
    std::cout << "------------------------------------------\n";
    
    std::cout << "\n⚙️  CONFIGURAÇÃO ATUAL:\n";
    std::cout << "   Força inicial: " << g_config.initialStrength << " pixels\n";
    std::cout << "   Força máxima:  " << g_config.maxStrength << " pixels\n";
    std::cout << "   Aleatoriedade: " << g_config.randomness << " pixels\n";
    std::cout << "   Suavização:    " << g_config.movementSmoothing << "x\n";
    std::cout << "   X-Jitter:      " << (g_config.useXJitter ? "Ativado" : "Desativado") << "\n";
    std::cout << "   Intensidade X: ";
    switch(g_config.xJitterIntensity) {
        case 1: std::cout << "Sutil (Recomendado)"; break;
        case 2: std::cout << "Moderado"; break;
        case 3: std::cout << "Forte"; break;
        default: std::cout << "Desativado"; break;
    }
    std::cout << "\n";
    
    std::cout << "\n🖱️  COMO USAR:\n";
    std::cout << "   1. Pressione F1 para ATIVAR\n";
    std::cout << "   2. Segure o botão ESQUERDO do mouse\n";
    std::cout << "   3. O mouse compensará o recuo naturalmente\n";
    std::cout << "   4. Use [Home] para ajustar tremidas no eixo X\n";
    std::cout << "\n🇧🇷 MADE IN BRAZIL - Anti-Detecção Aprimorada\n";
    
    ShowStatus();
}

void ShowMessage(const std::string& msg) {
    ClearScreen();
    ShowHeader();
    std::cout << "\n🔔 " << msg << "\n\n";
    std::cout << "Pressione qualquer tecla para continuar...\n";
    std::cin.get();
    ShowMainMenu();
}

void ShowWelcome() {
    ClearScreen();
    std::cout << "==========================================\n";
    std::cout << "   BEM-VINDO AO CONTROLE DE RECUO PRO\n";
    std::cout << "==========================================\n";
    std::cout << "\n✅ Programa iniciado com sucesso!\n";
    std::cout << "✅ Sistema de X-Jitter ativado (tremidas naturais)\n";
    std::cout << "✅ Pausas aleatórias DESATIVADAS para fluidez máxima\n";
    std::cout << "\nPressione ENTER para continuar...\n";
    std::cin.get();
}

bool LoadConfig(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::ofstream out(filename);
        out << "[General]\n"
               "ToggleKey = 0x70\n"
               "IncreaseKey = 0x21\n"
               "DecreaseKey = 0x22\n"
               "ExitKey = 0x2D\n"
               "XJitterKey = 0x24\n"  // Home key
               "\n"
               "[Recoil]\n"
               "InitialStrength = 4\n"
               "MaxStrength = 12\n"
               "Acceleration = 1\n"
               "Randomness = 2\n"
               "MinDelay = 5\n"
               "MaxDelay = 10\n"
               "UseProgression = 1\n"
               "HumanizationFactor = 3\n"
               "PatternVariation = 2\n"
               "UseRandomPauses = 0\n"  // DESATIVADO POR PADRÃO
               "MinPauseDuration = 1\n"
               "MaxPauseDuration = 5\n"
               "MovementSmoothing = 2\n"
               "UseXJitter = 1\n"
               "XJitterIntensity = 1\n"
               "XJitterFrequency = 70\n";
        out.close();
        LogEvent("Arquivo config.ini criado com valores padrão (X-Jitter ativado)");
        return true;
    }

    std::string line;
    std::string section;
    while (std::getline(file, line)) {
        size_t start = line.find_first_not_of(" \t\r\n");
        if (start == std::string::npos || line[start] == ';' || line[start] == '#')
            continue;

        if (line[start] == '[') {
            size_t end = line.find(']', start);
            if (end != std::string::npos) {
                section = line.substr(start + 1, end - start - 1);
            }
            continue;
        }

        size_t eq = line.find('=', start);
        if (eq == std::string::npos) continue;
        
        std::string key = line.substr(start, eq - start);
        std::string value = line.substr(eq + 1);
        
        key.erase(0, key.find_first_not_of(" \t"));
        key.erase(key.find_last_not_of(" \t") + 1);
        value.erase(0, value.find_first_not_of(" \t"));
        value.erase(value.find_last_not_of(" \t") + 1);

        UINT intValue = 0;
        if (value.find("0x") == 0 || value.find("0X") == 0) {
            std::sscanf(value.c_str(), "%x", &intValue);
        } else {
            try {
                intValue = static_cast<UINT>(std::stoi(value));
            } catch (...) {
                continue;
            }
        }

        if (section == "General") {
            if (key == "ToggleKey") g_config.toggleKey = intValue;
            else if (key == "IncreaseKey") g_config.increaseKey = intValue;
            else if (key == "DecreaseKey") g_config.decreaseKey = intValue;
            else if (key == "ExitKey") g_config.exitKey = intValue;
        } else if (section == "Recoil") {
            if (key == "InitialStrength") g_config.initialStrength = static_cast<int>(intValue);
            else if (key == "MaxStrength") g_config.maxStrength = static_cast<int>(intValue);
            else if (key == "Acceleration") g_config.acceleration = static_cast<int>(intValue);
            else if (key == "Randomness") g_config.randomness = static_cast<int>(intValue);
            else if (key == "MinDelay") g_config.minDelay = static_cast<int>(intValue);
            else if (key == "MaxDelay") g_config.maxDelay = static_cast<int>(intValue);
            else if (key == "UseProgression") g_config.useProgression = (intValue != 0);
            else if (key == "HumanizationFactor") g_config.humanizationFactor = static_cast<int>(intValue);
            else if (key == "PatternVariation") g_config.patternVariation = static_cast<int>(intValue);
            else if (key == "UseRandomPauses") g_config.useRandomPauses = (intValue != 0);
            else if (key == "MinPauseDuration") g_config.minPauseDuration = static_cast<int>(intValue);
            else if (key == "MaxPauseDuration") g_config.maxPauseDuration = static_cast<int>(intValue);
            else if (key == "MovementSmoothing") g_config.movementSmoothing = static_cast<int>(intValue);
            else if (key == "UseXJitter") g_config.useXJitter = (intValue != 0);
            else if (key == "XJitterIntensity") g_config.xJitterIntensity = static_cast<int>(intValue);
            else if (key == "XJitterFrequency") g_config.xJitterFrequency = static_cast<int>(intValue);
        }
    }
    
    // Garantir valores válidos para X-Jitter
    g_config.xJitterIntensity = (std::max)(0, (std::min)(g_config.xJitterIntensity, 3));
    g_xJitterActive = g_config.useXJitter;
    
    LogEvent("Configurações carregadas com sucesso");
    return true;
}

bool SaveConfig(const std::string& filename) {
    std::ofstream file(filename);
    if (!file.is_open()) {
        LogEvent("Erro ao salvar configurações");
        return false;
    }
    
    file << "[General]\n"
         << "ToggleKey = 0x" << std::hex << g_config.toggleKey << "\n"
         << "IncreaseKey = 0x" << g_config.increaseKey << "\n"
         << "DecreaseKey = 0x" << g_config.decreaseKey << "\n"
         << "ExitKey = 0x" << g_config.exitKey << "\n"
         << "XJitterKey = 0x24\n"  // Home key
         << "\n"
         << "[Recoil]\n"
         << std::dec
         << "InitialStrength = " << g_config.initialStrength << "\n"
         << "MaxStrength = " << g_config.maxStrength << "\n"
         << "Acceleration = " << g_config.acceleration << "\n"
         << "Randomness = " << g_config.randomness << "\n"
         << "MinDelay = " << g_config.minDelay << "\n"
         << "MaxDelay = " << g_config.maxDelay << "\n"
         << "UseProgression = " << (g_config.useProgression ? 1 : 0) << "\n"
         << "HumanizationFactor = " << g_config.humanizationFactor << "\n"
         << "PatternVariation = " << g_config.patternVariation << "\n"
         << "UseRandomPauses = " << (g_config.useRandomPauses ? 1 : 0) << "\n"
         << "MinPauseDuration = " << g_config.minPauseDuration << "\n"
         << "MaxPauseDuration = " << g_config.maxPauseDuration << "\n"
         << "MovementSmoothing = " << g_config.movementSmoothing << "\n"
         << "UseXJitter = " << (g_config.useXJitter ? 1 : 0) << "\n"
         << "XJitterIntensity = " << g_config.xJitterIntensity << "\n"
         << "XJitterFrequency = " << g_config.xJitterFrequency << "\n";
    
    LogEvent("Configurações salvas com sucesso");
    return true;
}

bool RegisterHotkeys() {
    if (!RegisterHotKey(NULL, ID_HK_TOGGLE, MOD_NOREPEAT, g_config.toggleKey)) {
        LogEvent("Falha ao registrar tecla F1");
        return false;
    }
    if (!RegisterHotKey(NULL, ID_HK_INCREASE, MOD_NOREPEAT, g_config.increaseKey)) {
        LogEvent("Falha ao registrar PgUp");
        return false;
    }
    if (!RegisterHotKey(NULL, ID_HK_DECREASE, MOD_NOREPEAT, g_config.decreaseKey)) {
        LogEvent("Falha ao registrar PgDn");
        return false;
    }
    if (!RegisterHotKey(NULL, ID_HK_EXIT, MOD_NOREPEAT, g_config.exitKey)) {
        LogEvent("Falha ao registrar Insert");
        return false;
    }
    // Nova hotkey para X-Jitter (tecla Home = 0x24)
    if (!RegisterHotKey(NULL, ID_HK_XJITTER, MOD_NOREPEAT, 0x24)) {
        LogEvent("Falha ao registrar Home (X-Jitter)");
        return false;
    }
    
    LogEvent("Hotkeys registradas com sucesso");
    return true;
}

// 🔑 CORRIGIDO: Passagem por referência (&) para atualizar lastJitterTime
int ApplyXJitter(int baseDx, int shotCount, DWORD& lastJitterTime) {
    if (!g_xJitterActive || g_config.xJitterIntensity == 0) {
        return baseDx;
    }
    
    DWORD currentTime = GetTickCount();
    int jitter = 0;
    
    // Aplica jitter apenas em intervalos regulares para naturalidade
    if (currentTime - lastJitterTime >= (DWORD)g_config.xJitterFrequency) {
        lastJitterTime = currentTime;
        
        // Intensidade baseada na configuração
        int maxJitter = g_config.xJitterIntensity; // 1, 2 ou 3 pixels
        
        // Padrão de tremida: suave e aleatória
        jitter = (rand() % (maxJitter * 2 + 1)) - maxJitter;
        
        // Adicionar "respiração" natural (variação senoidal)
        float breathFactor = (sin(currentTime / 150.0f) * 0.7f + 0.7f);
        jitter = (int)(jitter * breathFactor);
        
        // Reduzir jitter em rajadas longas para estabilidade
        if (shotCount > 25) {
            jitter = (int)(jitter * 0.6f);
        }
    }
    
    return baseDx + jitter;
}

void RecoilThread() {
    int cycle = 0;
    bool wasShooting = false;
    int consecutiveShots = 0;
    float breathPhase = 0.0f;
    DWORD lastJitterTime = 0;
    
    LogEvent("Thread de recoil iniciada");
    
    while (g_running) {
        bool isShooting = g_active && (GetAsyncKeyState(VK_LBUTTON) & 0x8000);
        
        if (isShooting) {
            if (!wasShooting) {
                cycle = 0;
                consecutiveShots = 0;
                breathPhase = (float)(rand() % 100) / 100.0f;
                lastJitterTime = GetTickCount();
                
                // Delay inicial mínimo para naturalidade
                int reactionDelay = rand() % 15 + 5;
                Sleep(reactionDelay);
                LogEvent("Iniciado disparo - Delay reação: " + std::to_string(reactionDelay) + "ms");
            }
            
            consecutiveShots++;
            
            // Calcula força com progressão natural
            int strength = g_config.initialStrength;
            if (g_config.useProgression) {
                float progress = (float)cycle / 30.0f;
                if (progress > 1.0f) progress = 1.0f;
                
                strength = g_config.initialStrength + 
                          (int)((g_config.maxStrength - g_config.initialStrength) * 
                          (progress * progress * progress));
                
                // Variação baseada em tiros consecutivos
                if (consecutiveShots > 10) {
                    int variation = (rand() % (g_config.patternVariation * 2 + 1)) - g_config.patternVariation;
                    strength += variation;
                }
                
                // Humanização com "respiração"
                if (g_config.humanizationFactor > 0) {
                    breathPhase += 0.08f;
                    float breathWave = (sin(breathPhase) + 1.0f) / 2.0f;
                    int humanVariation = (int)((breathWave - 0.5f) * g_config.humanizationFactor * 0.7f);
                    strength += humanVariation;
                }
            }
            
            strength = (std::max)(1, (std::min)(strength, g_config.maxStrength));
            g_currentStrength = strength;
            
            int dy = strength;
            int dx = 0;
            
            // Aleatoriedade horizontal suave
            if (g_config.randomness > 0) {
                float breathPattern = (float)((sin(GetTickCount() / 333.0f + breathPhase) * 0.4f + 0.6f));
                dx = (int)((rand() % (2 * g_config.randomness + 1) - g_config.randomness) * breathPattern);
            }
            
            // 🔑 APLICA X-JITTER AQUI (micro-tremidas naturais)
            dx = ApplyXJitter(dx, consecutiveShots, lastJitterTime);
            
            // Suavização de movimento
            if (g_config.movementSmoothing > 1) {
                int steps = (std::max)(1, g_config.movementSmoothing);
                for (int i = 0; i < steps; i++) {
                    INPUT input = {0};
                    input.type = INPUT_MOUSE;
                    
                    if (i == steps - 1) {
                        input.mi.dx = dx - (dx / steps) * (steps - 1);
                        input.mi.dy = dy - (dy / steps) * (steps - 1);
                    } else {
                        input.mi.dx = dx / steps;
                        input.mi.dy = dy / steps;
                    }
                    
                    input.mi.dwFlags = MOUSEEVENTF_MOVE;
                    SendInput(1, &input, sizeof(INPUT));
                    
                    if (steps > 2 && i < steps - 1) {
                        Sleep(1);
                    }
                }
            } else {
                INPUT input = {0};
                input.type = INPUT_MOUSE;
                input.mi.dx = dx;
                input.mi.dy = dy;
                input.mi.dwFlags = MOUSEEVENTF_MOVE;
                SendInput(1, &input, sizeof(INPUT));
            }
            
            // Delay com variação humana (SEM PAUSAS ABRUPTAS)
            int baseDelay = g_config.minDelay;
            if (g_config.maxDelay > g_config.minDelay) {
                baseDelay = g_config.minDelay + 
                           (rand() % (g_config.maxDelay - g_config.minDelay + 1));
            }
            
            int finalDelay = baseDelay;
            
            // Variação sutil de delay (sem pausas longas)
            if (rand() % 100 < 5 && finalDelay < g_config.maxDelay) {
                finalDelay += rand() % 4 + 1; // Máximo +5ms
            }
            
            // Redução sutil em rajadas longas
            if (consecutiveShots > 25) {
                finalDelay = (std::max)(g_config.minDelay, finalDelay - 1);
            }
            
            // ❌ REMOVIDO: Pausas aleatórias longas que quebravam a fluidez
            
            Sleep(finalDelay);
            cycle++;
            
        } else {
            if (wasShooting) {
                cycle = 0;
                consecutiveShots = 0;
                LogEvent("Disparo encerrado");
            }
            g_currentStrength = 0;
            Sleep(8); // Polling mais rápido para resposta imediata
        }
        
        wasShooting = isShooting;
    }
    
    LogEvent("Thread de recoil encerrada");
}

int main() {
    try {
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleCP(CP_UTF8);
        srand((unsigned int)time(nullptr)); // Mais aleatório que GetTickCount
        
        LogEvent("=== PROGRAMA INICIADO ===");
        
        if (!LoadConfig("config.ini")) {
            std::cerr << "Erro ao carregar config.ini. Usando valores padrão." << std::endl;
            LogEvent("Erro ao carregar config.ini - usando padrões");
            Sleep(2000);
        }

        ShowWelcome();

        if (!RegisterHotkeys()) {
            std::cerr << "\n❌ ERRO: Não foi possível registrar as teclas!\n";
            std::cerr << "Execute o programa como ADMINISTRADOR.\n";
            std::cerr << "\nPressione ENTER para sair...\n";
            LogEvent("ERRO: Falha no registro de hotkeys");
            std::cin.get();
            return 1;
        }

        ShowMainMenu();

        std::thread recoilThread(RecoilThread);

        MSG msg = {0};
        while (GetMessage(&msg, NULL, 0, 0)) {
            if (msg.message == WM_HOTKEY) {
                switch (msg.wParam) {
                    case ID_HK_TOGGLE: {
                        g_active = !g_active;
                        MessageBeep(g_active ? MB_OK : MB_ICONASTERISK);
                        LogEvent(std::string("Toggle: ") + (g_active ? "ATIVADO" : "DESATIVADO"));
                        ClearScreen();
                        ShowMainMenu();
                        break;
                    }
                    
                    case ID_HK_INCREASE: {
                        g_config.maxStrength = (std::min)(g_config.maxStrength + 2, 50);
                        g_config.initialStrength = (std::min)(g_config.initialStrength + 1, g_config.maxStrength);
                        MessageBeep(MB_OK);
                        SaveConfig("config.ini");
                        LogEvent("Força aumentada - Max: " + std::to_string(g_config.maxStrength));
                        ShowMessage("✅ Força aumentada para: " + std::to_string(g_config.maxStrength));
                        break;
                    }
                    
                    case ID_HK_DECREASE: {
                        g_config.maxStrength = (std::max)(g_config.maxStrength - 2, 2);
                        g_config.initialStrength = (std::min)(g_config.initialStrength, g_config.maxStrength);
                        MessageBeep(MB_ICONASTERISK);
                        SaveConfig("config.ini");
                        LogEvent("Força diminuída - Max: " + std::to_string(g_config.maxStrength));
                        ShowMessage("🔽 Força diminuída para: " + std::to_string(g_config.maxStrength));
                        break;
                    }
                    
                    case ID_HK_XJITTER: {
                        g_xJitterActive = !g_xJitterActive;
                        std::string status = g_xJitterActive ? "ATIVADO" : "DESATIVADO";
                        MessageBeep(g_xJitterActive ? MB_OK : MB_ICONASTERISK);
                        LogEvent("X-Jitter: " + status);
                        
                        // Ciclo de intensidade ao ativar
                        if (g_xJitterActive) {
                            g_config.xJitterIntensity = (g_config.xJitterIntensity % 3) + 1;
                            SaveConfig("config.ini");
                        }
                        
                        ClearScreen();
                        ShowMainMenu();
                        ShowMessage("🎯 X-Jitter " + status + 
                                   (g_xJitterActive ? " (Intensidade: " + std::to_string(g_config.xJitterIntensity) + "/3)" : ""));
                        break;
                    }
                    
                    case ID_HK_EXIT: {
                        ClearScreen();
                        std::cout << "\n👋 Encerrando programa...\n";
                        LogEvent("Programa encerrado pelo usuário");
                        g_running = false;
                        PostQuitMessage(0);
                        break;
                    }
                }
            }
        }

        if (recoilThread.joinable()) {
            recoilThread.join();
        }

        UnregisterHotKey(NULL, ID_HK_TOGGLE);
        UnregisterHotKey(NULL, ID_HK_INCREASE);
        UnregisterHotKey(NULL, ID_HK_DECREASE);
        UnregisterHotKey(NULL, ID_HK_EXIT);
        UnregisterHotKey(NULL, ID_HK_XJITTER);
        
        LogEvent("=== PROGRAMA ENCERRADO ===\n");
        
    }
    catch (const std::exception& e) {
        std::cerr << "Erro fatal: " << e.what() << std::endl;
        LogEvent(std::string("Erro fatal: ") + e.what());
        system("pause");
        return 1;
    }

    return 0;
}