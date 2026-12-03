#include <mod/amlmod.h>
#include <mod/logger.h>
#include <mod/config.h>
#include <stdint.h>

MYMODCFG(local.cjlegendaroubo, CJLegendaRoubo, 1.0, user)

#define PED_TYPE_COP 6

typedef void (*AddMsgQ_t)(const char*, uint16_t*, uint32_t, uint16_t, bool);
static AddMsgQ_t AddMsgQ = nullptr;
static uint32_t *g_timeMs = nullptr, g_vtAuto = 0, g_vtBike = 0;

static void* g_lastPlayer = nullptr;
static uint32_t g_stealUntil = 0, g_lastSubMs = 0, g_prevT = 0;
static int g_vehKind = 0; // 0=carro, 1=moto/bike, 2=viatura

static const char* FALAS_CARRO[] = {
    "CJ: Sai fora do carro, parceiro!",
    "CJ: Vou precisar disso aqui emprestado!",
    "CJ: Desce logo! Esse carro agora e meu!",
    "CJ: Valeu pela carona, otario!",
    "CJ: Passa pra ca! Eu to com pressa!",
    "CJ: Foi mal, mas eu preciso mais desse carro que voce!",
    "CJ: Vai andando que faz bem pra saude!",
    "CJ: Pula fora antes que fique feio!"
};

static const char* FALAS_MOTO[] = {
    "CJ: Bela moto! Valeu por esquentar o banco!",
    "CJ: Sai da moto agora!",
    "CJ: Vou dar uma volta com isso aqui!",
    "CJ: Desce dessa moto, mano!"
};

static const char* FALAS_POLICIA[] = {
    "CJ: Valeu pela viatura, policial!",
    "CJ: Desce do carro da policia agora!",
    "CJ: Emprestado da policia de Los Santos!"
};

static void ShowSub(const char* txt) {
    if(!AddMsgQ || !txt) return;
    uint16_t w[128];
    int i = 0;
    for(; txt[i] && i < 127; ++i) w[i] = (uint16_t)(uint8_t)txt[i];
    w[i] = 0;
    AddMsgQ("CJSUB", w, 3000, 0, false);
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
                uint32_t vt = *(uint32_t*)v;
                if(PedType(d) == PED_TYPE_COP) g_vehKind = 2;
                else if(vt == g_vtBike) g_vehKind = 1;
                else g_vehKind = 0;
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
    }
}

DECL_HOOKv(CPed_Say, void* self, uint16_t phraseId, uint32_t delay, float prob, uint8_t ovr, uint8_t force, uint8_t fe)
{
    CPed_Say(self, phraseId, delay, prob, ovr, force, fe);
    if(!g_lastPlayer || self != g_lastPlayer) return;

    uint32_t now = *g_timeMs;
    if(now > g_stealUntil || now - g_lastSubMs < 1500) return;

    g_lastSubMs = now;
    uint32_t idx = (uint32_t)phraseId ^ (now >> 4);
    if(g_vehKind == 2)      ShowSub(FALAS_POLICIA[idx % 3]);
    else if(g_vehKind == 1) ShowSub(FALAS_MOTO[idx % 4]);
    else                    ShowSub(FALAS_CARRO[idx % 8]);
}

DECL_HOOKv(PlayerPed_ProcessControl, void* self)
{
    PlayerPed_ProcessControl(self);
    uint32_t now = *g_timeMs;
    if(self != g_lastPlayer || now < g_prevT) {
        g_lastPlayer = self; g_stealUntil = 0; g_lastSubMs = 0;
    }
    g_prevT = now;
}

#define SYM(v, t, n) if(!(v = (t)aml->GetSym(h, n))) return
extern "C" void OnModLoad()
{
    void* h = aml->GetLibHandle("libGTASA.so"); if(!h) return;
    SYM(AddMsgQ, AddMsgQ_t, "_ZN9CMessages15AddMessageJumpQEPKcPtjtb");
    SYM(g_timeMs, uint32_t*, "_ZN6CTimer22m_snTimeInMillisecondsE");
    uint32_t vtA = (uint32_t)aml->GetSym(h, "_ZTV11CAutomobile");
    uint32_t vtB = (uint32_t)aml->GetSym(h, "_ZTV5CBike");
    if(!vtA || !vtB) return; g_vtAuto = vtA + 8; g_vtBike = vtB + 8;

    HOOKSYM(EnterCar_CreateFirstSubTask, h, "_ZN20CTaskComplexEnterCar18CreateFirstSubTaskEP4CPed");
    HOOKSYM(DragPedOut_StartAnim, h, "_ZN28CTaskSimpleCarSlowDragPedOut9StartAnimEPK4CPed");
    HOOKSYM(CPed_Say, h, "_ZN4CPed3SayEtjfhhh");
    HOOKSYM(PlayerPed_ProcessControl, h, "_ZN10CPlayerPed14ProcessControlEv");
    }
