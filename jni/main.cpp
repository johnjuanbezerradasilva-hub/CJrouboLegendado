#include <mod/amlmod.h>
#include <mod/logger.h>
#include <mod/config.h>
#include <stdint.h>
#include "falas.h"

MYMODCFG(local.cjlegendaroubo, CJLegendaRoubo, 1.0, user)

// 0 = legenda embaixo (precisa de "Legendas" ON no menu do jogo)
// 1 = caixa de texto do jogo (aparece sempre)
#define MODO_AVISO 1

typedef void  (*AddMsgQ_t)(const char*, uint16_t*, uint32_t, uint16_t, bool);
typedef void  (*Help_t)(const char*, uint16_t*, bool, bool, bool, unsigned);
typedef float (*GetStat_t)(uint16_t);

static AddMsgQ_t AddMsgQ = nullptr;
static Help_t SetHelp = nullptr;
static GetStat_t GetStatValue = nullptr;
static uint32_t* g_timeMs = nullptr;

static void* g_lastPlayer = nullptr;
static uint32_t g_stealUntil = 0, g_lastSubMs = 0, g_prevT = 0, g_idx = 0;
static bool g_victimFemale = false;

static void ShowSub(const char* txt) {
    if(!txt) return;
    uint16_t w[160];
    int i = 0;
    for(; txt[i] && i < 159; ++i) w[i] = (uint16_t)(uint8_t)txt[i];
    w[i] = 0;
#if MODO_AVISO
    if(SetHelp) SetHelp("CJSUB", w, true, false, false, 3200);
#else
    if(AddMsgQ) AddMsgQ(nullptr, w, 3400, 0, false);
#endif
}

static void TriggerStealSub(uint32_t seed) {
    uint32_t now = *g_timeMs;
    if(now - g_lastSubMs < 2000) return;
    g_lastSubMs = now;

    uint32_t r = (seed ^ (g_idx++ * 2654435761u));
    bool isFat = GetStatValue && (GetStatValue(21) >= 500.0f);

    if(g_victimFemale && (r % 3 != 0)) {
        int n = (int)(sizeof(FALAS_MULHER) / sizeof(FALAS_MULHER[0]));
        ShowSub(FALAS_MULHER[r % n]);
    } else if(isFat && (r % 2 == 0)) {
        int n = (int)(sizeof(FALAS_GORDO) / sizeof(FALAS_GORDO[0]));
        ShowSub(FALAS_GORDO[r % n]);
    } else {
        int n = (int)(sizeof(FALAS_GERAL) / sizeof(FALAS_GERAL[0]));
        ShowSub(FALAS_GERAL[r % n]);
    }
}

static inline void* Drv(uint8_t* v) { return *(void**)(v + 0x464); }
static inline int PedType(void* p) { return *(int*)((uint8_t*)p + 0x59C); }

DECL_HOOK(void*, EnterCar_CreateFirstSubTask, void* self, void* ped)
{
    if(g_lastPlayer && ped == g_lastPlayer) {
        uint8_t* v = *(uint8_t**)((uint8_t*)self + 0x0C);
        if(v) {
            void* d = Drv(v);
            if(d && d != ped) {
                g_stealUntil = *g_timeMs + 5000;
                g_victimFemale = (PedType(d) == 5);
            }
        }
    }
    return EnterCar_CreateFirstSubTask(self, ped);
}

DECL_HOOKv(DragPedOut_StartAnim, void* self, const void* ped)
{
    DragPedOut_StartAnim(self, ped);
    if(g_lastPlayer && ped == g_lastPlayer) {
        g_stealUntil = *g_timeMs + 5000;
        TriggerStealSub(*g_timeMs);
    }
}

DECL_HOOKv(CPed_Say, void* self, uint16_t phraseId, uint32_t delay, float prob, uint8_t ovr, uint8_t force, uint8_t fe)
{
    CPed_Say(self, phraseId, delay, prob, ovr, force, fe);
    if(!g_lastPlayer || self != g_lastPlayer) return;
    if(*g_timeMs <= g_stealUntil) TriggerStealSub(phraseId);
}

DECL_HOOKv(PlayerPed_ProcessControl, void* self)
{
    PlayerPed_ProcessControl(self);
    uint32_t now = *g_timeMs;
    if(self != g_lastPlayer || now < g_prevT) {
        g_lastPlayer = self; g_stealUntil = 0; g_lastSubMs = 0; g_victimFemale = false;
    }
    g_prevT = now;
}

#define SYM(v, t, n) if(!(v = (t)aml->GetSym(h, n))) return
extern "C" void OnModLoad()
{
    void* h = aml->GetLibHandle("libGTASA.so"); if(!h) return;
    SYM(AddMsgQ, AddMsgQ_t, "_ZN9CMessages15AddMessageJumpQEPKcPtjtb");
    SYM(SetHelp, Help_t, "_ZN4CHud14SetHelpMessageEPKcPtbbbj");
    SYM(GetStatValue, GetStat_t, "_ZN6CStats12GetStatValueEt");
    SYM(g_timeMs, uint32_t*, "_ZN6CTimer22m_snTimeInMillisecondsE");

    HOOKSYM(EnterCar_CreateFirstSubTask, h, "_ZN20CTaskComplexEnterCar18CreateFirstSubTaskEP4CPed");
    HOOKSYM(DragPedOut_StartAnim, h, "_ZN28CTaskSimpleCarSlowDragPedOut9StartAnimEPK4CPed");
    HOOKSYM(CPed_Say, h, "_ZN4CPed3SayEtjfhhh");
    HOOKSYM(PlayerPed_ProcessControl, h, "_ZN10CPlayerPed14ProcessControlEv");
    }
