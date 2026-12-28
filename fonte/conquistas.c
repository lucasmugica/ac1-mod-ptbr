// binkw32.dll de mentira pro Assassin's Creed (PC, DX9 e DX10): repassa as 66 funções pra binkw32_orig.dll
// (pelo .def) e se pendura em Accomplishment::Update do jogo pra registrar quando uma conquista completa.
//
// O que o jogo faz (estudado no DX9 e conferido no DX10, mesmo código):
//   Accomplishment::Update(evento, saidas, x)  thiscall, ret 0xc. Estado em +8: 0 inativa, 1 ativa, 2 completa.
//   Ao completar grava 2 em +8 e chama as saídas (no PC todas vazias). Descrição (char*) em +0x10.
//   O id vem de GetObjectID(gerenciador, objeto, 0), o mesmo que o formatador "<accomplishment id=..." usa.
// Os endereços são achados na hora por padrão de bytes, então serve pras duas versões do executável.
//
// Log (append) em ac1-conquistas.log, ao lado desta DLL:
//   INICIO <unix> <exe> update=<va> idfn=<va> mgr=<va>      ou  ERRO <motivo>
//   VISTO <unix> <id> <estado> <descrição>                    primeira vez que cada conquista passa pelo Update
//   CONQUISTA <unix> <id> <descrição>                         estado passou pra 2 (completa), no Update ou vindo do save
//   ESTADO <unix> <id> <de> <para> <descrição>                 outra mudança de estado (ex.: voltou pro menu e carregou outro save)
// Compilando com -DAC1_AVISA_PLAYDEN, cada conquista completa tambem vira uma linha no steam-host.log do Playden (integracao com
// um programa de trofeus que nao faz parte deste projeto). A versao publicada e compilada SEM isso: so escreve no proprio log.
// Depois dos ganchos, se houver EaglePatchAC1.asi (controle, do Sergeanur) ou SubtitleSynchAC1.asi (legendas, do bloxtbc) ao lado
// desta DLL, carrega cada um e registra "MOD <unix> <arquivo> ok|ERRO". Sem o arquivo, nada muda e nada é registrado. O .ini dele vem da pasta atual.
// Textos em pt-BR (opcional): se houver um ac1-ptbr.bin ao lado desta DLL (traducao\gerar-bin.py), intercepta a busca de texto
// do jogo e devolve a tradução no lugar. Só troca quando o código E o texto em inglês batem com o esperado; nada é gravado no
// jogo. Registra "TEXTOS <unix> n=<quantos> busca=<va> busca2=<va> fixas=<quantas>@<va> ok|ERRO <motivo>". Sem o arquivo, a busca de texto fica intocada.
// Sem CRT e sem bibliotecas de importação: as funções do kernel32 são achadas pela PEB.

typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8; typedef unsigned long long u64;
#define NULL ((void*)0)

// ---- kernel32 pela PEB ----
typedef void* (__stdcall *GetProcAddress_t)(void*, const char*);
typedef int   (__stdcall *VirtualProtect_t)(void*, u32, u32, u32*);
typedef void* (__stdcall *VirtualAlloc_t)(void*, u32, u32, u32);
typedef void* (__stdcall *CreateFileA_t)(const char*, u32, u32, void*, u32, u32, void*);
typedef int   (__stdcall *WriteFile_t)(void*, const void*, u32, u32*, void*);
typedef void* (__stdcall *GetModuleHandleA_t)(const char*);
typedef u32   (__stdcall *GetModuleFileNameA_t)(void*, char*, u32);
typedef void  (__stdcall *GetSystemTimeAsFileTime_t)(u64*);
typedef int   (__stdcall *IsBadReadPtr_t)(const void*, u32);
typedef int   (__stdcall *FlushInstructionCache_t)(void*, const void*, u32);
typedef void* (__stdcall *GetCurrentProcess_t)(void);
typedef u32   (__stdcall *GetEnvironmentVariableA_t)(const char*, char*, u32);
typedef int   (__stdcall *CloseHandle_t)(void*);
typedef void* (__stdcall *LoadLibraryA_t)(const char*);
typedef u32   (__stdcall *GetFileAttributesA_t)(const char*);
typedef int   (__stdcall *ReadFile_t)(void*, void*, u32, u32*, void*);
typedef u32   (__stdcall *GetFileSize_t)(void*, u32*);

static VirtualProtect_t pVirtualProtect; static VirtualAlloc_t pVirtualAlloc; static CreateFileA_t pCreateFileA;
static WriteFile_t pWriteFile; static GetModuleHandleA_t pGetModuleHandleA; static GetModuleFileNameA_t pGetModuleFileNameA;
static GetSystemTimeAsFileTime_t pGetSystemTimeAsFileTime; static IsBadReadPtr_t pIsBadReadPtr;
static FlushInstructionCache_t pFlushInstructionCache; static GetCurrentProcess_t pGetCurrentProcess;
static CloseHandle_t pCloseHandle; static char steamlog[520] = "C:\\playden\\steam-host.log";

static int ieq(const u16* w, u16 n, const char* s) {   // compara nome UTF-16 sem caixa
    u16 i = 0;
    for (; i < n && s[i]; i++) { u16 a = w[i], b = (u8)s[i]; if (a >= 'A' && a <= 'Z') a += 32; if (b >= 'A' && b <= 'Z') b += 32; if (a != b) return 0; }
    return i == n && !s[i];
}
static int seq(const char* a, const char* b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void* acha_modulo(const char* nome) {
    u8* peb; __asm__ volatile("movl %%fs:0x30, %0" : "=r"(peb));
    u8* ldr = *(u8**)(peb + 0x0c);
    u8* cab = ldr + 0x0c; u8* e = *(u8**)cab;          // InLoadOrderModuleList
    while (e != cab) {
        u16 len = *(u16*)(e + 0x2c); u16* buf = *(u16**)(e + 0x30);   // BaseDllName
        if (buf && ieq(buf, len / 2, nome)) return *(void**)(e + 0x18);
        e = *(u8**)e;
    }
    return NULL;
}
static void* acha_export(u8* base, const char* nome) {
    u8* nt = base + *(u32*)(base + 0x3c); u32 rva = *(u32*)(nt + 0x78); if (!rva) return NULL;
    u8* ex = base + rva; u32 n = *(u32*)(ex + 0x18);
    u32* nomes = (u32*)(base + *(u32*)(ex + 0x20)); u16* ords = (u16*)(base + *(u32*)(ex + 0x24)); u32* fun = (u32*)(base + *(u32*)(ex + 0x1c));
    for (u32 i = 0; i < n; i++) if (seq((char*)base + nomes[i], nome)) return base + fun[ords[i]];
    return NULL;
}

// ---- log ----
static void* hlog = (void*)-1; static volatile long trava;
static char linha[512]; static u32 nl;
static void trancar(void) { while (__sync_lock_test_and_set(&trava, 1)) {} }
static void destrancar(void) { __sync_lock_release(&trava); }
static void put(const char* s) { while (*s && nl < sizeof(linha) - 2) linha[nl++] = *s++; }
static void puthex(u32 v) { char b[11]; b[0]='0'; b[1]='x'; for (int i = 0; i < 8; i++) { u32 d = (v >> (28 - 4*i)) & 15; b[2+i] = d < 10 ? '0'+d : 'a'+d-10; } b[10]=0; put(b); }
static void putdec(u32 v) { char b[11]; int i = 10; b[i] = 0; do { b[--i] = '0' + v % 10; v /= 10; } while (v); put(b + i); }
static void puttexto(const char* s) {   // descrição: só caracteres imprimíveis, até 200
    if (!s || pIsBadReadPtr(s, 1)) { put("-"); return; }
    for (int i = 0; i < 200 && s[i] && nl < sizeof(linha) - 2; i++) {
        u8 c = (u8)s[i]; linha[nl++] = (c < 32 || c == 127) ? ' ' : c;
        if ((((u32)(s + i + 1)) & 0xfff) == 0 && pIsBadReadPtr(s + i + 1, 1)) break;   // não atravessa pra página inválida
    }
}
static u32 agora(void) {   // segundos unix, sem divisão de 64 bits (sem compiler-rt)
    u64 ft; pGetSystemTimeAsFileTime(&ft); ft -= 116444736000000000ULL;
    u64 q = 0, r = 0; for (int i = 63; i >= 0; i--) { r = (r << 1) | ((ft >> i) & 1); if (r >= 10000000ULL) { r -= 10000000ULL; q |= 1ULL << i; } }
    return (u32)q;
}
static void fecha_linha(void) { u32 w; linha[nl++] = '\n'; if (hlog != (void*)-1) pWriteFile(hlog, linha, nl, &w, NULL); nl = 0; }
#ifdef AC1_AVISA_PLAYDEN
static void avisa_vigia(u32 id) {   // uma linha no formato do steam-host.log; abre e fecha a cada vez (o arquivo é do Playden)
    void* h = pCreateFileA(steamlog, 4 /*FILE_APPEND_DATA*/, 7 /*leitura|escrita|apagar compartilhados*/, NULL, 3 /*OPEN_EXISTING*/, 0x80, NULL);
    if (h == (void*)-1) return;
    put("ac1-conquistas: achievement: unlocked name="); puthex(id); put(" at ms=0"); linha[nl++] = '\n';
    u32 w; pWriteFile(h, linha, nl, &w, NULL); nl = 0; if (pCloseHandle) pCloseHandle(h);
}
#else
static void avisa_vigia(u32 id) { (void)id; }
#endif

// ---- gancho ----
typedef char (__fastcall *Update_t)(void* acc, void* edx, void* a1, void* a2, void* a3);
typedef u32  (__fastcall *GetId_t)(void* mgr, void* edx, void* obj, u32 criar);
static Update_t tramp; static GetId_t getid; static void* mgr;
#define MAXV 1024
// Cada conquista vista guarda id, último estado conhecido e, pra conferir que o objeto ainda é o mesmo, vtable (+0) e descrição (+0x10).
// O load do save grava o estado direto no objeto, sem passar pelo Update; por isso a mudança é notada comparando com o último
// estado conhecido, tanto quando o objeto passa pelo Update quanto numa varredura de todos os vistos a cada VARRE chamadas.
static void* vistos[MAXV]; static u32 ids[MAXV]; static int est[MAXV]; static void* vts[MAXV]; static void* descs[MAXV];
static volatile u32 nvistos; static u32 chamadas;
#define VARRE 64

static u32 id_de(void* acc) { return getid ? getid(mgr, NULL, acc, 0) : 0; }
static int estado_de(u32 i) {   // -1 se o objeto não parece mais o mesmo (liberado/reaproveitado)
    u8* a = vistos[i];
    if (pIsBadReadPtr(a, 0x14) || *(void**)a != vts[i] || *(void**)(a + 0x10) != descs[i]) return -1;
    int s = *(volatile int*)(a + 8); return (s >= 0 && s <= 2) ? s : -1;
}
static void muda(u32 i, int s) {   // com a trava
    if (s == 2) {
        put("CONQUISTA "); putdec(agora()); put(" "); puthex(ids[i]); put(" "); puttexto(descs[i]); fecha_linha();
        avisa_vigia(ids[i]);
    } else {
        put("ESTADO "); putdec(agora()); put(" "); puthex(ids[i]); put(" "); putdec((u32)est[i]); put(" "); putdec((u32)s); put(" "); puttexto(descs[i]); fecha_linha();
    }
    est[i] = s;
}
static int indice(void* acc) { u32 n = nvistos; for (u32 i = 0; i < n; i++) if (vistos[i] == acc) return (int)i; return -1; }
static char __fastcall Update(void* acc, void* edx, void* a1, void* a2, void* a3) {
    int antes = *(volatile int*)((u8*)acc + 8);
    char r = tramp(acc, edx, a1, a2, a3);
    int depois = *(volatile int*)((u8*)acc + 8);
    int i = indice(acc);
    u32 id = 0;
    if (i < 0) id = id_de(acc);   // fora da nossa trava: o GetObjectID usa a trava do jogo (evita ordem invertida de travas)
    trancar();
    if (i < 0) i = indice(acc);   // outra thread pode ter visto antes
    if (i < 0 && nvistos < MAXV) {
        u32 k = nvistos;
        vistos[k] = acc; ids[k] = id; est[k] = antes; vts[k] = *(void**)acc; descs[k] = *(void**)((u8*)acc + 0x10);
        nvistos = k + 1; i = (int)k;
        put("VISTO "); putdec(agora()); put(" "); puthex(id); put(" "); putdec((u32)antes); put(" "); puttexto(descs[k]); fecha_linha();
        if (antes == 2) avisa_vigia(id);
    }
    if (i >= 0 && estado_de((u32)i) == depois && depois != est[i]) muda((u32)i, depois);
    if (++chamadas % VARRE == 0)
        for (u32 j = 0; j < nvistos; j++) { int s = estado_de(j); if (s >= 0 && s != est[j]) muda(j, s); }
    destrancar();
    return r;
}

// procura bytes com curinga (0x100 = qualquer) dentro de [ini, fim)
static u8* procura(u8* ini, u8* fim, const u16* pad, u32 n) {
    for (u8* p = ini; p + n <= fim; p++) { u32 k = 0; while (k < n && (pad[k] == 0x100 || p[k] == pad[k])) k++; if (k == n) return p; }
    return NULL;
}
static u8* procura_txt(u8* ini, u8* fim, const char* s) {
    u32 n = 0; while (s[n]) n++;
    for (u8* p = ini; p + n <= fim; p++) { u32 k = 0; while (k < n && p[k] == (u8)s[k]) k++; if (k == n) return p; }
    return NULL;
}

static const u16 PAD_UPDATE[] = { 0x56,0x8B,0xF1,0x8B,0x46,0x08,0x85,0xC0,0x75,0x06,0x32,0xC0,0x5E,0xC2,0x0C,0x00,0x83,0xF8,0x02,0x74,0xF5,0x8B,0x4E,0x14 };

static void instala(void* eu) {
    u8* k32 = acha_modulo("kernel32.dll"); if (!k32) return;
    GetProcAddress_t gpa = (GetProcAddress_t)acha_export(k32, "GetProcAddress"); if (!gpa) return;
    pVirtualProtect = gpa(k32, "VirtualProtect"); pVirtualAlloc = gpa(k32, "VirtualAlloc"); pCreateFileA = gpa(k32, "CreateFileA");
    pWriteFile = gpa(k32, "WriteFile"); pGetModuleHandleA = gpa(k32, "GetModuleHandleA"); pGetModuleFileNameA = gpa(k32, "GetModuleFileNameA");
    pGetSystemTimeAsFileTime = gpa(k32, "GetSystemTimeAsFileTime"); pIsBadReadPtr = gpa(k32, "IsBadReadPtr");
    pFlushInstructionCache = gpa(k32, "FlushInstructionCache"); pGetCurrentProcess = gpa(k32, "GetCurrentProcess"); pCloseHandle = gpa(k32, "CloseHandle");
    GetEnvironmentVariableA_t genv = gpa(k32, "GetEnvironmentVariableA");
    if (genv) { char v[520]; u32 n = genv("AC1_STEAMLOG", v, sizeof v); if (n && n < sizeof v) { for (u32 i = 0; i <= n; i++) steamlog[i] = v[i]; } }
    if (!pVirtualProtect || !pVirtualAlloc || !pCreateFileA || !pWriteFile || !pGetModuleHandleA || !pGetModuleFileNameA || !pGetSystemTimeAsFileTime || !pIsBadReadPtr) return;

    char cam[600]; u32 n = pGetModuleFileNameA(eu, cam, 520); u32 barra = 0;
    for (u32 i = 0; i < n; i++) if (cam[i] == '\\' || cam[i] == '/') barra = i + 1;
    const char* nome = "ac1-conquistas.log"; u32 j = 0; while (nome[j]) { cam[barra + j] = nome[j]; j++; } cam[barra + j] = 0;
    hlog = pCreateFileA(cam, 4 /*FILE_APPEND_DATA*/, 3 /*leitura|escrita compartilhada*/, NULL, 4 /*OPEN_ALWAYS*/, 0x80, NULL);

    char exe[600]; u32 ne = pGetModuleFileNameA(NULL, exe, 520); u32 be = 0; for (u32 i = 0; i < ne; i++) if (exe[i] == '\\' || exe[i] == '/') be = i + 1;
    u8* base = pGetModuleHandleA(NULL); u8* nt = base + *(u32*)(base + 0x3c);
    u16 nsec = *(u16*)(nt + 6); u8* sec = nt + 24 + *(u16*)(nt + 20);
    u8 *ti = NULL, *tf = NULL, *ri = NULL, *rf = NULL;
    for (u16 i = 0; i < nsec; i++, sec += 40) {
        u8* a = base + *(u32*)(sec + 12); u8* f = a + *(u32*)(sec + 8);
        if (seq((char*)sec, ".text")) { ti = a; tf = f; } else if (seq((char*)sec, ".rdata")) { ri = a; rf = f; }
    }
    trancar();
    put("INICIO "); putdec(agora()); put(" "); put(exe + be);
    u8* upd = ti ? procura(ti, tf, PAD_UPDATE, sizeof PAD_UPDATE / 2) : NULL;
    // GetObjectID: perto do push do formato "<accomplishment id=..." há "mov ecx, gerenciador; call GetObjectID"
    u8* fmt = ri ? procura_txt(ri, rf, "<accomplishment id=\"0x%x\"") : NULL;
    if (fmt) {
        u16 pp[5] = { 0x68, (u32)fmt & 255, ((u32)fmt >> 8) & 255, ((u32)fmt >> 16) & 255, (u32)fmt >> 24 };
        u8* push = procura(ti, tf, pp, 5);
        if (push) for (u8* q = push - 0x100; q < push; q++) if (q[0] == 0xB9 && q[5] == 0xE8) { mgr = *(void**)(q + 1); getid = (GetId_t)(q + 10 + *(int*)(q + 6)); break; }
    }
    if (!upd) { put(" ERRO padrao do Update nao achado"); fecha_linha(); destrancar(); return; }
    put(" update="); puthex((u32)upd); put(" idfn="); puthex((u32)getid); put(" mgr="); puthex((u32)mgr);

    // trampolim: as 6 primeiras instruções (push esi; mov esi,ecx; mov eax,[esi+8]) + jmp de volta
    u8* t = pVirtualAlloc(NULL, 32, 0x3000, 0x40);
    if (!t) { put(" ERRO VirtualAlloc"); fecha_linha(); destrancar(); return; }
    for (int i = 0; i < 6; i++) t[i] = upd[i];
    t[6] = 0xE9; *(int*)(t + 7) = (int)(upd + 6 - (t + 11));
    tramp = (Update_t)t;
    u32 velho;
    if (!pVirtualProtect(upd, 6, 0x40, &velho)) { put(" ERRO VirtualProtect"); fecha_linha(); destrancar(); return; }
    upd[0] = 0xE9; *(int*)(upd + 1) = (int)((u8*)Update - (upd + 5)); upd[5] = 0x90;
    pVirtualProtect(upd, 6, velho, &velho);
    if (pFlushInstructionCache && pGetCurrentProcess) pFlushInstructionCache(pGetCurrentProcess(), upd, 6);
    put(" ok"); fecha_linha(); destrancar();
}

// ---- textos em pt-BR ----
// Texto do jogo: objeto com std::wstring em +8 (letras em +0xc se couberem 7, senão ponteiro; tamanho +0x1c; capacidade +0x20) e o
// código em +0x24. A busca (thiscall, ret 4) recebe ponteiro pro código e devolve o objeto ou nulo.
typedef void* (__fastcall *Busca_t)(void* pacote, void* edx, const u32* codigo);
typedef struct { u32 id, hen, n, off; } Reg;
typedef struct { u8 obj[0x40]; void* volatile src; void* srcletras; u32 srcn; u32 pad; } Falso;
static Busca_t busca_orig, busca2_orig; static u8* ptb; static u32 nreg; static Falso* falsos;
static const u16 PAD_BUSCA[] = { 0x53,0x55,0x56,0x8B,0x71,0x08,0x3B,0x71,0x0C,0x57,0x8D,0x79,0x04,0x76,0x05,0xE8,0x100,0x100,0x100,0x100,0x8B,0x6C,0x24,0x14,
    0x8B,0x5F,0x08,0x39,0x5F,0x04,0x76,0x05,0xE8,0x100,0x100,0x100,0x100,0x85,0xFF,0x74,0x04,0x3B,0xFF,0x74,0x05,0xE8,0x100,0x100,
    0x100,0x100,0x3B,0xF3,0x74,0x3F,0x85,0xFF,0x75,0x05,0xE8,0x100,0x100,0x100,0x100,0x3B,0x77,0x08,0x72,0x05,0xE8,0x100,0x100,0x100,
    0x100,0x8B,0x06,0x8B,0x48,0x24,0x3B,0x4D,0x00,0x74,0x0F,0x3B,0x77,0x08,0x72,0x05,0xE8,0x100,0x100,0x100,0x100,0x83,0xC6,0x04,
    0xEB,0xB6,0x3B,0x77,0x08,0x72,0x05,0xE8,0x100,0x100,0x100,0x100,0x8B,0x06,0x5F,0x5E,0x5D,0x5B,0xC2,0x04,0x00,0x5F,0x5E,0x5D };

// A segunda busca (DX10 0xbc4a80, DX9 0x8cd060) é igual por dentro, mas recebe o pacote direto: é a que os tutoriais, objetivos e textos
// de cada memória usam (pelo GetString de 0x440750). Sem ela, só menus e nomes de botão saem traduzidos.
static const u16 PAD_BUSCA2[] = { 0x53,0x55,0x56,0x8D,0x71,0x04,0x57,0x8B,0x7E,0x04,0x3B,0x7E,0x08,0x76,0x05,0xE8,0x100,0x100,0x100,0x100,0x8B,0x6C,0x24,0x14,
    0x8B,0x5E,0x08,0x39,0x5E,0x04,0x76,0x05,0xE8,0x100,0x100,0x100,0x100,0x3B,0xF6,0x74,0x05,0xE8,0x100,0x100,0x100,0x100,0x3B,0xFB,
    0x74,0x36,0x3B,0x7E,0x08,0x72,0x05,0xE8,0x100,0x100,0x100,0x100,0x8B,0x07,0x8B,0x48,0x24,0x3B,0x4D,0x00,0x74,0x0F,0x3B,0x7E,
    0x08,0x72,0x05,0xE8,0x100,0x100,0x100,0x100,0x83,0xC7,0x04,0xEB,0xC3,0x3B,0x7E,0x08,0x72,0x05,0xE8,0x100,0x100,0x100,0x100,0x8B,
    0x07,0x5F,0x5E,0x5D,0x5B,0xC2,0x04,0x00,0x5F,0x5E,0x5D,0x33,0xC0,0x5B,0xC2,0x04,0x00 };

// Frases fixas: componente de tela sem texto da tabela usa a wstring guardada nele mesmo ("Lock with .. to fight", "Back", legenda do mapa...).
// Todas passam pelo "poe texto" do componente (DX10 0x443fb0, DX9 0xb469b0; thiscall, origem, aviso; ret 8), que so le a origem. No bin
// elas tem codigo 0 e sao achadas so pelo ingles.
static const u16 PAD_POE[] = { 0x6A,0xFF,0x68,0x100,0x100,0x100,0x100,0x64,0xA1,0x00,0x00,0x00,0x00,0x50,0x64,0x89,0x25,0x00,0x00,0x00,0x00,0x83,0xEC,0x58,
    0x53,0x55,0x56,0x57,0x33,0xDB,0x8D,0x79,0x54,0x89,0x4C,0x24,0x10,0x88,0x99,0x84,0x00,0x00,0x00,0x8B,0xCF,0xE8,0x100,0x100,
    0x100,0x100,0xC7,0x44,0x24,0x2C,0x07,0x00,0x00,0x00,0x89,0x5C,0x24,0x28,0x66,0x89,0x5C,0x24,0x18,0x8B,0x6C,0x24,0x78,0x8B,
    0x45,0x14 };
typedef void (__fastcall *Poe_t)(void* eu, void* edx, const void* origem, u32 aviso);
typedef struct { u32 proxy; union { u16 c[8]; const u16* p; } b; u32 n, cap; } Wstr;
static Poe_t poe_orig; static Wstr* fixas; static u32 nfix, maxfix;
static const void* traduz_fixa(const u8* w) {
    u32 n = *(const u32*)(w + 0x14); if (!n || n > maxfix) return w;
    const u16* t = *(const u32*)(w + 0x18) >= 8 ? *(const u16* const*)(w + 4) : (const u16*)(w + 4); if (!t) return w;
    u32 h = 0x811c9dc5u; for (u32 k = 0; k < n; k++) h = (h ^ t[k]) * 0x01000193u;
    const Reg* r = (const Reg*)(ptb + 8); u32 a = 0, b = nfix; while (a < b) { u32 m = (a + b) / 2; if (r[m].hen < h) a = m + 1; else b = m; }
    return a < nfix && r[a].hen == h ? (const void*)&fixas[a] : w;
}
static void __fastcall Poe(void* eu, void* edx, const void* origem, u32 aviso) { poe_orig(eu, edx, origem ? traduz_fixa(origem) : origem, aviso); }

static void* traduz(u8* e) {
    u32 id = *(u32*)(e + 0x24), n = *(u32*)(e + 0x1c); const Reg* r = (const Reg*)(ptb + 8);
    u32 a = 0, b = nreg; while (a < b) { u32 m = (a + b) / 2; if (r[m].id < id) a = m + 1; else b = m; }
    if (a >= nreg || r[a].id != id || n > 8000) return e;
    const u16* t = *(u32*)(e + 0x20) >= 8 ? *(const u16**)(e + 0xc) : (const u16*)(e + 0xc);
    u32 h = 0, tem = 0;
    for (u32 i = a; i < nreg && r[i].id == id; i++) {
        Falso* f = &falsos[i];
        if (f->src != e || f->srcletras != (void*)t || f->srcn != n) {
            if (!tem) { h = 0x811c9dc5u; for (u32 k = 0; k < n; k++) h = (h ^ t[k]) * 0x01000193u; tem = 1; }
            if (r[i].hen != h) continue;
            for (u32 k = 0; k < 0x28; k += 4) if (k < 0xc || k > 0x20) *(u32*)(f->obj + k) = *(u32*)(e + k);
            const u16* p = (const u16*)(ptb + r[i].off);
            if (r[i].n < 8) { for (u32 k = 0; k <= r[i].n; k++) ((u16*)(f->obj + 0xc))[k] = p[k]; *(u32*)(f->obj + 0x20) = 7; }
            else { *(const u16**)(f->obj + 0xc) = p; *(u32*)(f->obj + 0x20) = r[i].n; }
            *(u32*)(f->obj + 0x1c) = r[i].n; f->srcletras = (void*)t; f->srcn = n; __sync_synchronize(); f->src = e;
        }
        return f->obj;
    }
    return e;
}
static void* __fastcall Busca(void* pacote, void* edx, const u32* codigo) { u8* e = busca_orig(pacote, edx, codigo); return e ? traduz(e) : NULL; }
static void* __fastcall Busca2(void* pacote, void* edx, const u32* codigo) { u8* e = busca2_orig(pacote, edx, codigo); return e ? traduz(e) : NULL; }
// troca o começo da função (nb bytes = instruções inteiras, sem endereço relativo) por um salto pra nossa; *orig recebe o trampolim pra original
static const char* desvia(u8* alvo, void* nossa, void* orig, int nb) {
    u8* tr = pVirtualAlloc(NULL, 32, 0x3000, 0x40); u32 velho; if (!tr) return "trampolim";
    for (int i = 0; i < nb; i++) tr[i] = alvo[i];
    tr[nb] = 0xE9; *(int*)(tr + nb + 1) = (int)(alvo + nb - (tr + nb + 5)); *(void**)orig = tr;
    if (!pVirtualProtect(alvo, nb, 0x40, &velho)) return "protecao";
    alvo[0] = 0xE9; *(int*)(alvo + 1) = (int)((u8*)nossa - (alvo + 5)); for (int i = 5; i < nb; i++) alvo[i] = 0x90; pVirtualProtect(alvo, nb, velho, &velho);
    if (pFlushInstructionCache && pGetCurrentProcess) pFlushInstructionCache(pGetCurrentProcess(), alvo, nb);
    return NULL;
}

static void instala_textos(void* eu) {
    u8* k32 = acha_modulo("kernel32.dll"); GetProcAddress_t gpa = k32 ? (GetProcAddress_t)acha_export(k32, "GetProcAddress") : NULL;
    if (!gpa || !pGetModuleFileNameA || !pCreateFileA || !pVirtualAlloc || !pVirtualProtect || !pCloseHandle) return;
    ReadFile_t ler = gpa(k32, "ReadFile"); GetFileSize_t tam = gpa(k32, "GetFileSize"); if (!ler || !tam) return;
    const char* nome = "ac1-ptbr.bin"; char cam[600]; u32 n = pGetModuleFileNameA(eu, cam, 520), barra = 0, j = 0, lido = 0;
    for (u32 i = 0; i < n; i++) if (cam[i] == '\\' || cam[i] == '/') barra = i + 1;
    while (nome[j]) { cam[barra + j] = nome[j]; j++; } cam[barra + j] = 0;
    void* f = pCreateFileA(cam, 0x80000000u, 1, NULL, 3, 0x80, NULL); if (f == (void*)-1) return;
    u32 t = tam(f, NULL); const char* erro = NULL; u8 *alvo = NULL, *alvo2 = NULL, *alvo3 = NULL;
    if (t < 24 || t > 0x400000) erro = "tamanho"; else {
        ptb = pVirtualAlloc(NULL, t, 0x3000, 4);
        if (!ptb || !ler(f, ptb, t, &lido, NULL) || lido != t) erro = "leitura";
        else if (*(u32*)ptb != 0x31425450u || !(nreg = *(u32*)(ptb + 4)) || nreg > (t - 8) / 16) erro = "formato";
        else { const Reg* r = (const Reg*)(ptb + 8); for (u32 i = 0; i < nreg && !erro; i++) if (r[i].off >= t || (r[i].off & 1) || r[i].n >= (t - r[i].off) / 2 || (i && r[i].id < r[i-1].id)) erro = "indice"; }
    }
    pCloseHandle(f);
    if (!erro && !(falsos = pVirtualAlloc(NULL, nreg * sizeof(Falso), 0x3000, 4))) erro = "memoria";
    if (!erro) {
        u8* base = pGetModuleHandleA(NULL); u8* nt = base + *(u32*)(base + 0x3c); u16 nsec = *(u16*)(nt + 6); u8* sec = nt + 24 + *(u16*)(nt + 20);
        u8 *ti = NULL, *tf = NULL; for (u16 i = 0; i < nsec; i++, sec += 40) if (seq((char*)sec, ".text")) { ti = base + *(u32*)(sec + 12); tf = ti + *(u32*)(sec + 8); }
        alvo = ti ? procura(ti, tf, PAD_BUSCA, sizeof PAD_BUSCA / 2) : NULL;
        if (!alvo) erro = "busca nao achada"; else if (procura(alvo + 1, tf, PAD_BUSCA, sizeof PAD_BUSCA / 2)) erro = "busca repetida";
        if (!erro) { alvo2 = procura(ti, tf, PAD_BUSCA2, sizeof PAD_BUSCA2 / 2); if (!alvo2) erro = "busca2 nao achada"; else if (procura(alvo2 + 1, tf, PAD_BUSCA2, sizeof PAD_BUSCA2 / 2)) erro = "busca2 repetida"; }
        if (!erro) { alvo3 = procura(ti, tf, PAD_POE, sizeof PAD_POE / 2); if (alvo3 && procura(alvo3 + 1, tf, PAD_POE, sizeof PAD_POE / 2)) alvo3 = NULL; }
    }
    if (!erro) erro = desvia(alvo, Busca, &busca_orig, 6);
    if (!erro) erro = desvia(alvo2, Busca2, &busca2_orig, 6);
    // frases fixas: se algo falhar aqui, só elas ficam em inglês
    if (!erro) {
        const Reg* r = (const Reg*)(ptb + 8); while (nfix < nreg && !r[nfix].id) nfix++;
        if (nfix && alvo3 && (fixas = pVirtualAlloc(NULL, nfix * sizeof(Wstr), 0x3000, 4))) {
            for (u32 i = 0; i < nfix; i++) {
                const u16* p = (const u16*)(ptb + r[i].off); fixas[i].n = r[i].n;
                if (r[i].n < 8) { for (u32 k = 0; k <= r[i].n; k++) fixas[i].b.c[k] = p[k]; fixas[i].cap = 7; } else { fixas[i].b.p = p; fixas[i].cap = r[i].n; }
            }
            maxfix = 200; if (desvia(alvo3, Poe, &poe_orig, 7)) alvo3 = NULL;
        } else alvo3 = NULL;
    }
    trancar(); put("TEXTOS "); putdec(agora()); put(" n="); putdec(nreg); put(" busca="); puthex((u32)alvo); put(" busca2="); puthex((u32)alvo2); put(" fixas="); putdec(nfix); put("@"); puthex((u32)alvo3); if (erro) { put(" ERRO "); put(erro); } else put(" ok"); fecha_linha(); destrancar();
}

static void carrega_mod(void* eu, const char* nome) {
    u8* k32 = acha_modulo("kernel32.dll"); GetProcAddress_t gpa = k32 ? (GetProcAddress_t)acha_export(k32, "GetProcAddress") : NULL;
    if (!gpa || !pGetModuleFileNameA || !pGetSystemTimeAsFileTime) return;
    LoadLibraryA_t ll = gpa(k32, "LoadLibraryA"); GetFileAttributesA_t attr = gpa(k32, "GetFileAttributesA"); if (!ll || !attr) return;
    char cam[600]; u32 n = pGetModuleFileNameA(eu, cam, 520), barra = 0, j = 0;
    for (u32 i = 0; i < n; i++) if (cam[i] == '\\' || cam[i] == '/') barra = i + 1;
    while (nome[j]) { cam[barra + j] = nome[j]; j++; } cam[barra + j] = 0;
    if (attr(cam) == 0xffffffff) return;
    void* m = ll(cam);   // fora da trava do log; o mod só depende do kernel32
    trancar(); put("MOD "); putdec(agora()); put(" "); put(nome); put(m ? " ok" : " ERRO"); fecha_linha(); destrancar();
}

// ---- indetectavel (opcional) ----
// So liga se houver um ac1-invisivel.txt ao lado desta DLL. O jogo tem um "Invisible" de teste dos desenvolvedores: BhvAssassin+0xbdc
// diferente de 0 faz a visao dos NPCs descartar o jogador. So dois pontos leem esse campo, ambos "cmp byte [eax+0xbdc], 0" (DX10
// 0xd1a4cb, no fim do teste de distancia e angulo, e 0xfdea6b). Cada um vira "cmp byte [invisivel], 0", do mesmo tamanho; depois disso
// ligar e desligar so muda a variavel, sem mexer em codigo. Comeca ligado, ou desligado se o arquivo comecar com '0'.
// L3+R3 segurados por 0,6 s alternam, com vibracao longa (ligou) ou curta (desligou). O controle e visto na propria leitura do jogo
// (entradas ord2/ord3 da XINPUT1_3 na tabela de importacao), sem nenhuma leitura a mais.
// Registra "INVISIVEL <unix> estado=<0|1> visao=<va> visao2=<va> controle=<0|1> ok|ERRO <motivo>" e uma linha a cada troca.
typedef u32 (__stdcall *XGet_t)(u32, u8*); typedef u32 (__stdcall *XSet_t)(u32, const u16*); typedef u32 (__stdcall *Tick_t)(void);
__attribute__((used)) volatile u8 invisivel; static XGet_t xget; static XSet_t xset; static Tick_t tick;
static u32 combo_ini, vib_fim; static u8 combo, combo_feito, vibrando;
__attribute__((used)) void* esconde_orig; __attribute__((used)) void* golpe_orig; static void anota_usos(void);
static u32 __stdcall XGet(u32 n, u8* st) {
    u32 r = xget(n, st); if (r || n || !st) return r;           // so o primeiro controle, e so leitura que deu certo
    u32 t = tick(); u16 bt = *(u16*)(st + 4);
    if ((bt & 0x00C0) == 0x00C0) {
        if (!combo) { combo = 1; combo_feito = 0; combo_ini = t; }
        else if (!combo_feito && t - combo_ini >= 600) {
            combo_feito = 1; invisivel = !invisivel;
            if (xset) { u16 v[2] = { 0xA000, 0xA000 }; xset(0, v); vibrando = 1; vib_fim = t + (invisivel ? 700 : 200); }
            trancar(); put("INVISIVEL "); putdec(agora()); put(" estado="); putdec(invisivel); put(" botao"); fecha_linha(); if (esconde_orig) anota_usos(); destrancar();
        }
    } else combo = 0;
    if (vibrando && (int)(t - vib_fim) >= 0) { u16 v[2] = { 0, 0 }; vibrando = 0; xset(0, v); }
    return r;
}
static int troca_ptr(void** onde, void* novo) {
    u32 velho; if (!pVirtualProtect(onde, 4, 4, &velho)) return 0;
    *onde = novo; pVirtualProtect(onde, 4, velho, &velho); return 1;
}
static int liga_controle(u8* base, u8* nt) {
    u32 rva = *(u32*)(nt + 24 + 104); if (!rva) return 0;
    for (u32* d = (u32*)(base + rva); d[3]; d += 5) {
        const char* a = (char*)base + d[3]; const char* b = "xinput1_3.dll";
        while (*b && ((*a >= 'A' && *a <= 'Z') ? *a + 32 : *a) == *b) { a++; b++; }
        if (*b || *a || !d[0]) continue;
        u32* nomes = (u32*)(base + d[0]); void** iat = (void**)(base + d[4]); void** g = NULL;
        for (u32 i = 0; nomes[i]; i++) { if (nomes[i] == 0x80000002u) g = &iat[i]; if (nomes[i] == 0x80000003u) xset = (XSet_t)iat[i]; }
        if (!g || !*g) return 0;
        xget = (XGet_t)*g; return troca_ptr(g, XGet);
    }
    return 0;
}
// Segunda parte (v8): "azul o tempo todo". Cortar a visao nao bastava: esbarrao, morte vista e alerta geral nao passam por ela.
// O gerente do alerta (um por jogador, achado por 0x4aabf0) responde "esta escondido?" em 0xd51770(tipo): ecx = gerente+0x28, tipo 0 =
// escondido (feno, banco), 1 = passa despercebido de perto, 2 = outra coisa (nao mexemos). E a mesma pergunta que o feno responde com sim.
// So respondemos "sim" para quem e guarda, alerta ou evento de perigo (lista de enderecos de retorno, conferida uma a uma na instalacao: cada
// um tem de ser uma chamada para essa funcao); o lado do jogador, a camera e as condicoes de missao recebem a resposta verdadeira.
// A funcao original so estraga eax e edx, e ha quem conte com o ecx depois dela (0xcd2330): por isso o desvio guarda ecx e edx.
// Em 0xce2b70 o proprio golpe final liga o alerta geral (o modo gerente+0x60, que as missoes comparam em 0xd6ccc8): ligado, devolve 0.
#define NQ 28
static const u32 QUEM[NQ] = { 0xcd66aa,0xcd7ac8,0xce226c,0xd26885,0xd26892,0xd8b342,0xe59481,0xfdea57,0xfe3479,0x10576e5,0x1075395,0x107863c,0x10797a2,0x1082591,
    0x1089ab8,0x1093845,0x1094be2,0x1095552,0x10957ee,0x1095a36,0x109be66,0x10a3cce,0x10a40de,0x1136c05,0x1155d59,0x1155d6f,0x115fd0d,0x1160ea1 };
__attribute__((used)) u32 golpes; static u32 usos[NQ], linhas_modo, modo_ant = 0xffffffffu;
static void anota_usos(void) {   // com a trava; em duas linhas para caber
    for (u32 i = 0; i < NQ; i++) { if (i % 14 == 0) { if (i) fecha_linha(); put("INVISIVEL usos"); } if (usos[i]) { put(" "); puthex(QUEM[i]); put("="); putdec(usos[i]); } }
    put(" golpes="); putdec(golpes); fecha_linha();
}
__attribute__((used)) int __cdecl decide_esconde(u8* gerente28, u32 volta) {
    u32 m = (*(u32*)(gerente28 + 0x34) << 8) | (*(u32*)(gerente28 + 0x38) & 0xff);   // +0x5c e +0x60 do gerente
    if (m != modo_ant && linhas_modo < 400) { modo_ant = m; linhas_modo++; trancar(); put("INVISIVEL "); putdec(agora()); put(" alerta="); putdec(m >> 8); put(" geral="); putdec(m & 0xff); put(" quem="); puthex(volta); fecha_linha(); destrancar(); }
    if (!invisivel) return 0;
    for (u32 i = 0; i < NQ; i++) if (QUEM[i] == volta) { usos[i]++; return 1; }
    return 0;
}
__asm__(".text\n.globl _nossa_esconde\n_nossa_esconde:\n  cmpl $1, 4(%esp)\n  ja 1f\n  pushl %ecx\n  pushl %edx\n  pushl 8(%esp)\n  pushl %ecx\n  call _decide_esconde\n"
    "  addl $8, %esp\n  popl %edx\n  popl %ecx\n  testl %eax, %eax\n  je 1f\n  movl $1, %eax\n  ret $4\n1:\n  jmp *_esconde_orig\n"
    ".globl _nossa_golpe\n_nossa_golpe:\n  cmpb $0, _invisivel\n  je 2f\n  incl _golpes\n  xorl %eax, %eax\n  ret $8\n2:\n  jmp *_golpe_orig\n");
extern void nossa_esconde(void); extern void nossa_golpe(void);
static const u16 PAD_ESCONDE[] = { 0x8B,0x41,0x04,0x85,0xC0,0x74,0x30,0x8B,0x54,0x24,0x04,0x85,0xD2,0x75,0x0A,0x85,0x41,0x0C,0x74,0x23,0xB0,0x01,0xC2,0x04,0x00,0x83,0xFA,0x01 };
static const u16 PAD_GOLPE[] = { 0x8B,0x44,0x24,0x08,0x85,0xC0,0x56,0x8B,0xF1,0x74,0x18,0x8D,0x88,0xA8,0x00,0x00,0x00,0x8A,0x01,0x24,0x07,0x3C,0x02,0x75,0x0A,0xE8 };
static const char* instala_esconde(u8* ti, u8* tf) {
    u8* e = procura(ti, tf, PAD_ESCONDE, sizeof PAD_ESCONDE / 2); u8* g = procura(ti, tf, PAD_GOLPE, sizeof PAD_GOLPE / 2);
    if (!e || !g) return "nao achado";
    if (procura(e + 1, tf, PAD_ESCONDE, sizeof PAD_ESCONDE / 2) || procura(g + 1, tf, PAD_GOLPE, sizeof PAD_GOLPE / 2)) return "repetido";
    for (u32 i = 0; i < NQ; i++) { u8* v = (u8*)QUEM[i]; if (v - 5 < ti || v >= tf || v[-5] != 0xE8 || v + *(int*)(v - 4) != e) return "lista nao confere"; }
    const char* erro = desvia(e, nossa_esconde, &esconde_orig, 5); if (erro) return erro;
    return desvia(g, nossa_golpe, &golpe_orig, 6);
}
static const u16 PAD_VISAO[] = { 0x80,0xB8,0xDC,0x0B,0x00,0x00,0x00,0x74,0x04,0xC6,0x47,0x18,0x00 };
static const u16 PAD_VISAO2[] = { 0x80,0xB8,0xDC,0x0B,0x00,0x00,0x00,0x0F,0x85 };
static void instala_invisivel(void* eu) {
    u8* k32 = acha_modulo("kernel32.dll"); GetProcAddress_t gpa = k32 ? (GetProcAddress_t)acha_export(k32, "GetProcAddress") : NULL;
    if (!gpa || !pGetModuleFileNameA || !pCreateFileA || !pVirtualProtect || !pCloseHandle || !pGetSystemTimeAsFileTime) return;
    ReadFile_t ler = gpa(k32, "ReadFile"); tick = gpa(k32, "GetTickCount"); if (!ler || !tick) return;
    const char* nome = "ac1-invisivel.txt"; char cam[600]; u32 n = pGetModuleFileNameA(eu, cam, 520), barra = 0, j = 0, lido = 0; u8 c = '1';
    for (u32 i = 0; i < n; i++) if (cam[i] == '\\' || cam[i] == '/') barra = i + 1;
    while (nome[j]) { cam[barra + j] = nome[j]; j++; } cam[barra + j] = 0;
    void* f = pCreateFileA(cam, 0x80000000u, 1, NULL, 3, 0x80, NULL); if (f == (void*)-1) return;
    ler(f, &c, 1, &lido, NULL); pCloseHandle(f);
    u8* base = pGetModuleHandleA(NULL); u8* nt = base + *(u32*)(base + 0x3c); u16 nsec = *(u16*)(nt + 6); u8* sec = nt + 24 + *(u16*)(nt + 20);
    u8 *ti = NULL, *tf = NULL; for (u16 i = 0; i < nsec; i++, sec += 40) if (seq((char*)sec, ".text")) { ti = base + *(u32*)(sec + 12); tf = ti + *(u32*)(sec + 8); }
    const char* erro = NULL; const char* esc = "sem visao"; int ctl = 0;
    u8* a = ti ? procura(ti, tf, PAD_VISAO, sizeof PAD_VISAO / 2) : NULL; u8* b = ti ? procura(ti, tf, PAD_VISAO2, sizeof PAD_VISAO2 / 2) : NULL;
    if (!a || !b) erro = "visao nao achada";
    else if (procura(a + 1, tf, PAD_VISAO, sizeof PAD_VISAO / 2) || procura(b + 1, tf, PAD_VISAO2, sizeof PAD_VISAO2 / 2)) erro = "visao repetida";
    if (!erro) {
        u32 va, vb;
        if (!pVirtualProtect(a, 7, 0x40, &va)) erro = "protecao";
        else if (!pVirtualProtect(b, 7, 0x40, &vb)) { pVirtualProtect(a, 7, va, &va); erro = "protecao"; }
        else {
            invisivel = c != '0';
            u8* s[2] = { a, b }; for (int i = 0; i < 2; i++) { s[i][1] = 0x3D; *(u32*)(s[i] + 2) = (u32)&invisivel; }   // 80 3D end32 00
            pVirtualProtect(a, 7, va, &va); pVirtualProtect(b, 7, vb, &vb);
            if (pFlushInstructionCache && pGetCurrentProcess) { pFlushInstructionCache(pGetCurrentProcess(), a, 7); pFlushInstructionCache(pGetCurrentProcess(), b, 7); }
            ctl = liga_controle(base, nt);
            esc = instala_esconde(ti, tf);
        }
    }
    trancar(); put("INVISIVEL "); putdec(agora()); put(" estado="); putdec(invisivel); put(" visao="); puthex((u32)a); put(" visao2="); puthex((u32)b); put(" controle="); putdec((u32)ctl); put(" escondido="); put(esc ? esc : "1");
    if (erro) { put(" ERRO "); put(erro); } else put(" ok"); fecha_linha(); destrancar();
}

// ---- bandeiras e templarios no mapa (opcional) ----
// So liga se houver um ac1-mapa.bin ao lado desta DLL (mapa\gerar-mapa.py). O jogo tem os tipos de icone 16 (Templar) e 17 (Flag), com
// desenho proprio, mas nao os usa. Depois que ele monta a propria lista de marcadores, passamos os nossos pela mesma funcao dele:
//   tela do mapa: antes de 0x103a5e0 (pagina, giro), que poe Altair e o cursor por cima; quem recebe e o visitante em pagina+0x64
//   radar: no fim de 0xe716d0 (radar), so com radar+0x50 preenchido; o visitante fica em radar+0x78. O jogo so remonta essa lista de vez em
//   quando e gruda na borda o que esta longe; por isso, antes de cada desenho (0xe711c0), a parte nossa da lista (radar+0xb8, quantidade em
//   +0xbc) fica so com o que falta pegar e esta dentro do raio (radar+0x84); posicao vazia o jogo pula
// Os tipos 16 (grupo 5) e 17 (grupo 6) saem na camada das bolinhas, a mesma dos guardas (tipo 15). O numero que o jogo guarda por grupo e a
// ordem de profundidade, 0 e valido. Se a tela nao tiver essa camada, usamos os tipos 19 e 18, das missoes de informante (grupo 0).
// Filtros da legenda (0x10387e0, 0 a 3): o jogo so liga essa camada no 1 (tudo, com os guardas). Depois dele, ligamos as nossas assim:
//   0 Todos os Objetivos = bandeiras e templarios; 1 = nenhuma (pra nao misturar com as dos guardas); 2 = so bandeiras; 3 = so templarios.
// Lista de icones da pagina em +0xfc, quantidade em +0xf0; icone: +0 marcador, +0x28 bit 0 = aparece.
// Marcador (0x20 bytes): tipo, texto, dono (alca), mundo (alca), x, y, visivel. O dono e uma alca vazia nossa, uma por marcador, porque o
// radar junta marcadores de mesmo tipo e dono. "Visivel?" (0xe2a920) esconde os tipos 16 e 17: respondemos sim para os nossos e para a
// copia que o jogo faz ao escolher um deles como destino (gerente+0x5c). O que ja foi pego vem da propria conquista, na memoria:
// condicao = conquista+0x14 (classe 0xb8cff202), lista de indices em +0x1c, quantidade em +0x20. Nada e gravado no jogo nem no save.
typedef struct { u32 mundo, conq, ind, tipo, x, y; } Item;
typedef struct { u32 tipo, texto; void* dono; void* mundo; u32 x, y, vis, pad; } Marca;
typedef void (__fastcall *Visita_t)(void* v, void* edx, Marca* m, u32 fixo);
typedef void (__fastcall *MontaMapa_t)(void* pagina, void* edx, u32 giro);
typedef void (__fastcall *MontaRadar_t)(void* radar, void* edx);
typedef void (__fastcall *Filtra_t)(void* pagina, void* edx, u32 filtro);
#define NCQ 8
static Item* itens; static u32 nitens, opmapa; static u32 (*alcas)[4]; static u8** pgerente; static u8 *tx_i, *tx_f;
static MontaMapa_t monta_mapa_orig; static MontaRadar_t monta_radar_orig, desenha_radar_orig; static Filtra_t filtra_orig; __attribute__((used)) void* visivel_orig;
__attribute__((used)) Marca *marcas, *marcas_fim; __attribute__((used)) u8** gerente_ptr;
static u32 cq[NCQ], pego[NCQ][4], ncq, ult_mundo, ult_n = 0xffffffffu, linhas_mapa;
// 1 = lista lida (pego[c] preenchido), 0 = conquista ainda nao vista ou diferente do esperado
static int le_pegos(u32 c) {
    for (u32 i = nvistos; i-- > 0; ) {
        if (ids[i] != cq[c] || estado_de(i) < 0) continue;
        u8* k = *(u8**)((u8*)vistos[i] + 0x14); if (!k || pIsBadReadPtr(k, 0x24)) return 0;
        u8** vt = *(u8***)k; if (pIsBadReadPtr(vt, 0x18)) return 0;
        u8* f = vt[5]; if (f < tx_i || f + 6 > tx_f || f[0] != 0xB8 || *(u32*)(f + 1) != 0xb8cff202u) return 0;
        for (int q = 0; q < 4; q++) pego[c][q] = estado_de(i) == 2 ? 0xffffffffu : 0;
        u8* l = *(u8**)(k + 0x1c); u32 n = *(u32*)(k + 0x20) & 0x3fff; if (!n) return 1;
        if (n > 128 || pIsBadReadPtr(l, n)) return 0;
        for (u32 q = 0; q < n; q++) if (l[q] < 128) pego[c][l[q] >> 5] |= 1u << (l[q] & 31);
        return 1;
    }
    return 0;
}
static u8* mundo_atual(void) {   // alca do mundo aberto; o codigo dele fica em +0xc
    u8* g = *pgerente; u8* cid = g ? *(u8**)(g + 0xa8) : NULL; return cid ? *(u8**)cid : NULL;
}
static u32 le_todos(void) { u32 ok = 0; for (u32 c = 0; c < ncq; c++) if (le_pegos(c)) ok |= 1u << c; return ok; }
static int falta(u32 i, u32 ok) {
    u32 c = 0, k = itens[i].ind; while (c < ncq && cq[c] != itens[i].conq) c++;
    return (ok >> c & 1) && !(pego[c][k >> 5] >> (k & 31) & 1);
}
static u32 tipo_de(u32 i, u32* desenhos) {   // desenhos: a camada de cada grupo
    u32 g = itens[i].tipo == 16 ? 0 : 1;
    return (!(opmapa & 4) && desenhos[5 + g]) ? itens[i].tipo : 19 - g;
}
static void anota_mapa(const char* onde, u32 mundo, u32 n, u32 ok, u32* desenhos, u32 estilos) {
    if (linhas_mapa >= 500) return;
    linhas_mapa++; trancar(); put("MAPA "); putdec(agora()); put(onde); put(" mundo="); puthex(mundo); put(" faltam="); putdec(n); put(" listas="); puthex(ok);
    put(" desenhos="); for (int q = 0; q < 2; q++) { puthex(desenhos[5 + q]); put("/"); puthex(((u32*)estilos)[q]); put(" "); } fecha_linha(); destrancar();
}
static void __fastcall MontaMapa(void* pagina, void* edx, u32 giro) {
    u8* p = pagina; u8* al = mundo_atual(); void** vt = *(void***)(p + 0x64);
    if (al && vt && (u8*)vt[0] >= tx_i && (u8*)vt[0] < tx_f) {
        u32 mundo = *(u32*)(al + 0xc), n = 0, i = 0; while (i < nitens && itens[i].mundo != mundo) i++;
        if (i < nitens) {
            u32 ok = le_todos(), *des = (u32*)(p + 0x70), est2 = (u32)(p + 0xa4);
            for (; i < nitens && itens[i].mundo == mundo; i++) if (falta(i, ok)) { marcas[i].tipo = tipo_de(i, des); marcas[i].mundo = al; ((Visita_t)vt[0])(p + 0x64, NULL, &marcas[i], 0); n++; }
            if (mundo != ult_mundo || n != ult_n) { ult_mundo = mundo; ult_n = n; anota_mapa(" tela", mundo, n, ok, des, est2); }
        } else if (mundo != ult_mundo) { ult_mundo = mundo; ult_n = 0; anota_mapa(" tela (mundo sem coleta)", mundo, 0, 0, (u32*)(p + 0x70), (u32)(p + 0xa4)); }
    }
    monta_mapa_orig(pagina, edx, giro);
}
static void __fastcall Filtra(void* pagina, void* edx, u32 filtro) {
    filtra_orig(pagina, edx, filtro);
    u8* p = pagina; u32 f = filtro < 4 ? filtro : 0, n = *(u32*)(p + 0xf0), nossos = 0, vis = 0; u8** l = *(u8***)(p + 0xfc);
    if (!l || n > (*(u32*)(p + 0x100) & 0x3fff)) return;
    for (u32 i = 0; i < n; i++) {
        u8* w = l[i]; if (!w) continue; Marca* m = *(Marca**)w; if (m < marcas || m >= marcas + nitens) continue;
        u32 v = f == 0 || f == (itens[m - marcas].tipo == 17 ? 2u : 3u); w[0x28] = (u8)((w[0x28] & ~1u) | v); nossos++; vis += v;
    }
    static u32 ult = 0xffffffffu; u32 r = f << 24 | nossos << 12 | vis;
    if (r != ult && linhas_mapa < 500) { ult = r; linhas_mapa++; trancar(); put("MAPA "); putdec(agora()); put(" filtro="); putdec(f); put(" nossos="); putdec(nossos); put(" visiveis="); putdec(vis); fecha_linha(); destrancar(); }
}
static u8* rd; static u32 rd_ini, rd_n, rd_item, rd_ok, rd_vez, rd_mundo;   // parte nossa da lista do radar
static void __fastcall MontaRadar(void* radar, void* edx) {
    u8* r = radar; monta_radar_orig(radar, edx); rd_n = 0;
    u8* tela = *(u8**)(r + 0x50); u8* al = mundo_atual(); void** vt = *(void***)(r + 0x78);
    if (!tela || !al || !vt || (u8*)vt[0] < tx_i || (u8*)vt[0] >= tx_f) return;
    u32 mundo = *(u32*)(al + 0xc), i = 0; while (i < nitens && itens[i].mundo != mundo) i++;
    if (i >= nitens) return;
    u32 ini = *(u32*)(r + 0xbc) & 0x3fff, k = 0; rd_item = i;
    for (; i < nitens && itens[i].mundo == mundo; i++, k++) {   // todos, na ordem; quem aparece e decidido no desenho
        Marca* m = &marcas[nitens + i]; m->tipo = tipo_de(i, (u32*)(tela + 0x24)); m->mundo = al;
        ((Visita_t)vt[0])(r + 0x78, NULL, m, 0);
        if ((*(u32*)(r + 0xbc) & 0x3fff) != ini + k + 1) break;   // lista cheia ou recusado: fica com os que entraram
    }
    rd = r; rd_ini = ini; rd_n = k; rd_vez = 0;
    if (mundo != rd_mundo) { rd_mundo = mundo; anota_mapa(" radar", mundo, k, le_todos(), (u32*)(tela + 0x24), (u32)(tela + 0x19c)); }
}
// Opcao 8 do ac1-mapa.bin: com um Marcador do Jogador posto (gerente+0x5c, ativo no bit 0 de +0x74), o radar mostra so ele. Os outros saem da
// lista so durante o desenho (posicao vazia o jogo pula) e voltam em seguida, entao a lista do jogo continua a mesma. Os esconderijos (tipo 7),
// que o jogo so mostra em fuga, ficam. Se o marcador ainda nao entrou na lista, que o jogo remonta de vez em quando, nada e escondido.
#define MAXR 0x800
static Marca* guarda[MAXR];
static int mesmo(const Marca* a, const Marca* b) { return a == b || (a && a->tipo == b->tipo && a->dono == b->dono && a->mundo == b->mundo); }   // como 0xe02df0
// O jogo apaga o pin sozinho quando ele esta num objetivo e o objetivo acaba (desliga o bit 0 de gerente+0x74). As nossas marcas nao sao
// objetivos dele, entao fazemos igual: ao ver um pin novo, guardamos a bandeira ou templario que falta mais perto dele (ate 15 m) e, quando
// esse item entra na lista dos pegos, desligamos o mesmo bit. Pin longe de qualquer marca nossa fica como o jogo quer.
static int pin_alvo = -1; static u32 pin_x, pin_y, pin_visto, pin_solto, pin_vez;
static int pegou(int i, u32 ok) { u32 c = 0, k = itens[i].ind; while (c < ncq && cq[c] != itens[i].conq) c++; return (ok >> c & 1) && (pego[c][k >> 5] >> (k & 31) & 1); }
static void anota_pin(const char* t, int i) { if (linhas_mapa >= 500) return; linhas_mapa++; trancar(); put("MAPA "); putdec(agora()); put(t); if (i >= 0) { puthex(itens[i].conq); put("/"); putdec(itens[i].ind); } else put("nada"); fecha_linha(); destrancar(); }
static void cuida_pin(u8* g) {
    Marca* pin = (Marca*)(g + 0x5c); u8* al = mundo_atual();
    if (!(opmapa & 8)) return;
    if (!(*(g + 0x74) & 1) || !al || pin->mundo != al) { pin_visto = 0; pin_alvo = -1; return; }
    if (!pin_visto || pin->x != pin_x || pin->y != pin_y) {   // pin novo ou mudado de lugar
        if (pin_visto) { pin_visto = 0; pin_vez = 0; }
        if (pin_vez++ % 15) return;
        u32 ok = le_todos(), mundo = *(u32*)(al + 0xc); if (ok != (1u << ncq) - 1) return;   // conquistas ainda nao lidas: tenta de novo
        float px = *(float*)&pin->x, py = *(float*)&pin->y, melhor = 225.0f; pin_alvo = -1;
        for (u32 i = 0; i < nitens; i++) {
            if (itens[i].mundo != mundo || pegou((int)i, ok)) continue;
            if ((pin->tipo == 16 || pin->tipo == 17) && pin->dono == alcas[i]) { pin_alvo = (int)i; break; }
            float dx = *(float*)&itens[i].x - px, dy = *(float*)&itens[i].y - py, q = dx * dx + dy * dy;
            if (pin->tipo == 0x1a && q < melhor) { melhor = q; pin_alvo = (int)i; }
        }
        pin_x = pin->x; pin_y = pin->y; pin_visto = 1; pin_solto = 0; pin_vez = 0; anota_pin(" pin posto em ", pin_alvo); return;
    }
    if (pin_alvo < 0 || pin_vez++ % 15) return;
    if (pegou(pin_alvo, le_todos())) { *(g + 0x74) &= 0xfe; anota_pin(" pin tirado, pegou ", pin_alvo); pin_visto = 0; pin_alvo = -1; pin_solto = 1; }
}
// Opcao 16: sem pin, o radar mostra so as nossas bolinhas (e os esconderijos, em fuga). Com pin, vale a regra de cima: so ele.
// So onde ha bandeira ou templario; no laboratorio e nas memorias sem coleta o radar fica como o do jogo.
// Zoom (4o numero do cabecalho do ac1-mapa.bin, em decimos: 50 = 5x): o jogo desenha em distancia / raio (+0x84, metros) x tamanho na tela
// (+0x8c), entao basta aumentar o raio durante o desenho e devolver. So vale quando o radar esta so com as nossas bolinhas; com pin posto o
// raio e o normal, pra chegar com precisao. O jogo tem 64 vagas de icone (1 a 60 livres) e gasta ate 2 por marcador: ficam as PERTO mais
// proximas que faltam. Os esconderijos (tipo 7) seguem aparecendo so ate onde apareciam (1,5 x o raio normal).
#define PERTO 26
static float zoom = 1.0f, corta7, dist[2000];
static u32 so_as_bolinhas(u8* r, u8* g) {
    u32 n = *(u32*)(r + 0xbc) & 0x3fff, fora = 0, nossas = 0; Marca** l = *(Marca***)(r + 0xb8); Marca* pin = (Marca*)(g + 0x5c); static u32 ult = 0;
    if (!(opmapa & 16) || r != rd || !rd_n || !l || !n || n > MAXR || n < rd_ini + rd_n) return 0;
    int posto = *(g + 0x74) & 1;
    for (u32 i = 0; i < n; i++) {
        Marca* m = guarda[i] = l[i]; if (!m) continue;
        if (m >= marcas + nitens && m < marcas + 2 * nitens) { nossas++; continue; }
        if (m->tipo == 7 && corta7 > 0) {
            float dx = *(float*)&m->x - *(float*)(g + 0xb0), dy = *(float*)&m->y - *(float*)(g + 0xb4);
            if (dx * dx + dy * dy >= corta7 * corta7) { l[i] = NULL; fora++; continue; }
        }
        if (m->tipo != 7 && !(m == pin && posto)) { l[i] = NULL; fora++; }
    }
    if (!ult && linhas_mapa < 500) { ult = 1; linhas_mapa++; trancar(); put("MAPA "); putdec(agora()); put(" minimapa limpo, bolinhas="); putdec(nossas); put(" escondidos="); putdec(fora); put(" raio="); putdec((u32)*(float*)(r + 0x84)); put(" zoom_x10="); putdec((u32)(zoom * 10.0f + 0.5f)); fecha_linha(); destrancar(); }
    return n;
}
static u32 so_o_pin(u8* r, u8* g) {   // devolve quantas posicoes foram guardadas, 0 = nao mexeu
    u32 n = *(u32*)(r + 0xbc) & 0x3fff, achou = 0, fora = 0; Marca** l = *(Marca***)(r + 0xb8); Marca* pin = (Marca*)(g + 0x5c); u8* al = mundo_atual();
    static u32 ult = 0xffffffffu;
    if ((opmapa & 8) && (*(g + 0x74) & 1) && al && pin->mundo == al && l && n && n <= MAXR) for (u32 i = 0; i < n && !achou; i++) achou = mesmo(l[i], pin);
    if (achou) for (u32 i = 0; i < n; i++) { guarda[i] = l[i]; if (l[i] && l[i]->tipo != 7 && !mesmo(l[i], pin)) { l[i] = NULL; fora++; } }
    else if (pin_solto && !(opmapa & 16) && l && n && n <= MAXR && !(*(g + 0x74) & 1)) {   // acabamos de tirar: some do radar antes de o jogo remontar a lista
        u32 tem = 0; for (u32 i = 0; i < n; i++) { guarda[i] = l[i]; if (l[i] == pin) { l[i] = NULL; tem = 1; } }
        if (tem) return n;
    }
    if (achou != ult && linhas_mapa < 500) { ult = achou; linhas_mapa++; trancar(); put("MAPA "); putdec(agora()); put(" pin="); putdec(achou); put(" escondidos="); putdec(fora); fecha_linha(); destrancar(); }
    return achou ? n : so_as_bolinhas(r, g);
}
static void __fastcall DesenhaRadar(void* radar, void* edx) {
    u8* r = radar; u8* g = *pgerente; float raio0 = *(float*)(r + 0x84), raio = raio0; corta7 = 0;
    if (r == rd && rd_n && g && (*(u32*)(r + 0xbc) & 0x3fff) >= rd_ini + rd_n) {
        if (rd_vez++ % 30 == 0) rd_ok = le_todos();
        Marca** l = *(Marca***)(r + 0xb8) + rd_ini; float x = *(float*)(g + 0xb0), y = *(float*)(g + 0xb4);
        u8* al = mundo_atual(); int posto = (*(g + 0x74) & 1) && al && ((Marca*)(g + 0x5c))->mundo == al; u32 k = 0, mostra = 0;
        if (zoom > 1.0f && (opmapa & 16) && !posto && (*(u32*)(r + 0xbc) & 0x3fff) <= MAXR) raio = raio0 * zoom;
        for (; k < rd_n; k++) {
            Marca* m = &marcas[nitens + rd_item + k]; if (l[k] && l[k] != m) break;   // a lista nao e mais a que montamos
            float dx = *(float*)&m->x - x, dy = *(float*)&m->y - y;
            dist[k] = dx * dx + dy * dy; l[k] = dist[k] < raio * raio && falta(rd_item + k, rd_ok) ? m : NULL; if (l[k]) mostra++;
        }
        if (k < rd_n) raio = raio0;
        else if (raio != raio0) {
            corta7 = raio0 * 1.5f;
            for (; mostra > PERTO; mostra--) { u32 pior = rd_n; for (u32 j = 0; j < rd_n; j++) if (l[j] && (pior == rd_n || dist[j] > dist[pior])) pior = j; l[pior] = NULL; }
        }
    }
    u32 n = g && *(u8**)(r + 0x50) ? (cuida_pin(g), so_o_pin(r, g)) : 0; Marca** l = *(Marca***)(r + 0xb8);
    if (raio != raio0) *(float*)(r + 0x84) = raio;
    desenha_radar_orig(radar, edx);
    if (raio != raio0) *(float*)(r + 0x84) = raio0;
    if (n && l == *(Marca***)(r + 0xb8)) for (u32 i = 0; i < n; i++) l[i] = guarda[i];
}
__asm__(".text\n.globl _nossa_visivel\n_nossa_visivel:\n  cmpl _marcas, %ecx\n  jb 1f\n  cmpl _marcas_fim, %ecx\n  jb 2f\n"
    "1:\n  movl _gerente_ptr, %eax\n  movl (%eax), %eax\n  addl $0x5c, %eax\n  cmpl %eax, %ecx\n  jne 3f\n  movl (%ecx), %eax\n  subl $16, %eax\n  cmpl $1, %eax\n  ja 3f\n"
    "2:\n  movl $1, %eax\n  ret\n3:\n  jmp *_visivel_orig\n");
extern void nossa_visivel(void);
static const u16 PAD_MAPA[] = { 0x83,0xEC,0x08,0x53,0x56,0x8B,0xF1,0x8B,0x86,0xF0,0x00,0x00,0x00,0x57,0x8B,0x3D,0x100,0x100,0x100,0x100,0x50,0xE8,0x100,0x100,0x100,0x100,0x8B,0x8E,0xF0,0x00,0x00,0x00,0x51,0x8B,0xCE,0x89,0x86,0x18,0x01 };
static const u16 PAD_RADAR[] = { 0x6A,0xFF,0x68,0x100,0x100,0x100,0x100,0x64,0xA1,0x00,0x00,0x00,0x00,0x50,0x64,0x89,0x25,0x00,0x00,0x00,0x00,0x83,0xEC,0x34,0x55,0x8B,0x2D,0x100,0x100,0x100,0x100,0x57,0x8B,0xF9,0x8B,0x47,0x50,0x85,0xC0,0x89,0x6C,0x24,0x0C };
static const u16 PAD_DESENHA[] = { 0x55,0x8B,0xEC,0x83,0xE4,0xF0,0x81,0xEC,0xB4,0x00,0x00,0x00,0xA1,0x100,0x100,0x100,0x100,0x53,0x8B,0xD9,0x56,0x8B,0x73,0x50,0x85,0xF6,0x57,0x89,0x5C,0x24,0x38,0x89,0x44,0x24,0x24 };
static const u16 PAD_VISIVEL[] = { 0xA1,0x100,0x100,0x100,0x100,0x8A,0x80,0x92,0x00,0x00,0x00,0xA8,0x01,0x56,0x8B,0xF1,0x75,0x15,0x8B,0x0E,0x83,0xF9,0x11,0x77,0x31 };
static const u16 PAD_FILTRA[] = { 0x8B,0x44,0x24,0x04,0x83,0xEC,0x0C,0x53,0x55,0x83,0xF8,0x04,0x1B,0xED,0x57,0x23,0xE8,0x8B,0xF9,0x8B,0x0D,0x100,0x100,0x100,0x100,0x55,0xE8,0x100,0x100,0x100,0x100,0x83,0xBF,0xEC,0x00,0x00,0x00,0x00 };
static void instala_mapa(void* eu) {
    u8* k32 = acha_modulo("kernel32.dll"); GetProcAddress_t gpa = k32 ? (GetProcAddress_t)acha_export(k32, "GetProcAddress") : NULL;
    if (!gpa || !tramp || !pCloseHandle) return;   // sem o gancho das conquistas nao da pra saber o que ja foi pego
    ReadFile_t ler = gpa(k32, "ReadFile"); GetFileSize_t tam = gpa(k32, "GetFileSize"); if (!ler || !tam) return;
    const char* nome = "ac1-mapa.bin"; char cam[600]; u32 n = pGetModuleFileNameA(eu, cam, 520), barra = 0, j = 0, lido = 0;
    for (u32 i = 0; i < n; i++) if (cam[i] == '\\' || cam[i] == '/') barra = i + 1;
    while (nome[j]) { cam[barra + j] = nome[j]; j++; } cam[barra + j] = 0;
    void* f = pCreateFileA(cam, 0x80000000u, 1, NULL, 3, 0x80, NULL); if (f == (void*)-1) return;
    u32 t = tam(f, NULL); const char* erro = NULL; u32* b = NULL; u8 *a = NULL, *r = NULL, *v = NULL, *d = NULL, *fi = NULL;
    if (t < 16 || t > 0x10000) erro = "tamanho";
    else if (!(b = pVirtualAlloc(NULL, t, 0x3000, 4)) || !ler(f, b, t, &lido, NULL) || lido != t) erro = "leitura";
    else if (b[0] != 0x3150414Du || !b[1] || b[1] > 2000 || t != 16 + b[1] * sizeof(Item)) erro = "formato";
    pCloseHandle(f);
    if (!erro) {
        itens = (Item*)(b + 4); nitens = b[1]; opmapa = b[2]; if (b[3] > 10 && b[3] <= 200) zoom = (float)b[3] / 10.0f;
        for (u32 i = 0; i < nitens && !erro; i++) {
            if (itens[i].ind >= 128 || (itens[i].tipo != 16 && itens[i].tipo != 17) || (i && itens[i].mundo < itens[i-1].mundo)) { erro = "item"; break; }
            u32 c = 0; while (c < ncq && cq[c] != itens[i].conq) c++;
            if (c == ncq) { if (ncq == NCQ) erro = "conquistas demais"; else cq[ncq++] = itens[i].conq; }
        }
    }
    if (!erro) {
        u8* base = pGetModuleHandleA(NULL); u8* nt = base + *(u32*)(base + 0x3c); u16 nsec = *(u16*)(nt + 6); u8* sec = nt + 24 + *(u16*)(nt + 20);
        for (u16 i = 0; i < nsec; i++, sec += 40) if (seq((char*)sec, ".text")) { tx_i = base + *(u32*)(sec + 12); tx_f = tx_i + *(u32*)(sec + 8); }
        if (!tx_i) erro = "text"; else {
            a = procura(tx_i, tx_f, PAD_MAPA, sizeof PAD_MAPA / 2); r = procura(tx_i, tx_f, PAD_RADAR, sizeof PAD_RADAR / 2); v = procura(tx_i, tx_f, PAD_VISIVEL, sizeof PAD_VISIVEL / 2);
            d = procura(tx_i, tx_f, PAD_DESENHA, sizeof PAD_DESENHA / 2);
            fi = procura(tx_i, tx_f, PAD_FILTRA, sizeof PAD_FILTRA / 2);
            if (!a || !r || !v || !d || !fi) erro = "nao achado";
            else if (procura(a + 1, tx_f, PAD_MAPA, sizeof PAD_MAPA / 2) || procura(r + 1, tx_f, PAD_RADAR, sizeof PAD_RADAR / 2) || procura(v + 1, tx_f, PAD_VISIVEL, sizeof PAD_VISIVEL / 2) || procura(d + 1, tx_f, PAD_DESENHA, sizeof PAD_DESENHA / 2) || procura(fi + 1, tx_f, PAD_FILTRA, sizeof PAD_FILTRA / 2)) erro = "repetido";
            else { pgerente = *(u8***)(v + 1); if (*(u8***)(a + 16) != pgerente || *(u8***)(r + 27) != pgerente || *(u8***)(d + 13) != pgerente) erro = "gerente"; }
        }
    }
    if (!erro) {
        marcas = pVirtualAlloc(NULL, 2 * nitens * sizeof(Marca), 0x3000, 4); alcas = pVirtualAlloc(NULL, 2 * nitens * 16, 0x3000, 4);   // tela do mapa e radar
        if (!marcas || !alcas) erro = "memoria"; else {
            for (u32 i = 0; i < 2 * nitens; i++) {
                const Item* it = &itens[i % nitens]; alcas[i][1] = 0x40000000;   // contador alto: o jogo nunca chega a liberar
                marcas[i].tipo = it->tipo; marcas[i].dono = alcas[i]; marcas[i].x = it->x; marcas[i].y = it->y; marcas[i].vis = 1;
            }
            marcas_fim = marcas + 2 * nitens; gerente_ptr = pgerente;
            erro = desvia(v, nossa_visivel, &visivel_orig, 5);
            if (!erro && (opmapa & 1)) erro = desvia(fi, Filtra, &filtra_orig, 7);
            if (!erro && (opmapa & 1)) erro = desvia(a, MontaMapa, &monta_mapa_orig, 7);
            if (!erro && (opmapa & 2)) erro = desvia(d, DesenhaRadar, &desenha_radar_orig, 6);
            if (!erro && (opmapa & 2)) erro = desvia(r, MontaRadar, &monta_radar_orig, 7);
        }
    }
    trancar(); put("MAPA "); putdec(agora()); put(" itens="); putdec(nitens); put(" opcoes="); putdec(opmapa); put(" mapa="); puthex((u32)a); put(" radar="); puthex((u32)r); put(" desenha="); puthex((u32)d); put(" visivel="); puthex((u32)v); put(" filtra="); puthex((u32)fi); put(" gerente="); puthex((u32)pgerente);
    if (erro) { put(" ERRO "); put(erro); } else put(" ok"); fecha_linha(); destrancar();
}

int __stdcall DllMain(void* inst, u32 motivo, void* res) {
    (void)res;
    if (motivo == 1) { instala(inst); instala_textos(inst); carrega_mod(inst, "EaglePatchAC1.asi"); carrega_mod(inst, "SubtitleSynchAC1.asi"); instala_invisivel(inst); instala_mapa(inst); }
    return 1;
}

int _fltused = 0;   // exigido pelo ligador quando ha conta com float
// o compilador pode gerar chamadas a estas mesmo sem CRT
void* memset(void* d, int c, unsigned int n) { u8* p = d; while (n--) *p++ = (u8)c; return d; }
void* memcpy(void* d, const void* s, unsigned int n) { u8* p = d; const u8* q = s; while (n--) *p++ = *q++; return d; }
