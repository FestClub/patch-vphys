// Guards the unchecked NULL return of IVP_Friction_System::find_pair_of_cores in
// IVP_Impact_Solver_Long_Term::do_impact_of_two_objects (vphysics_srv.so, CS:S 32-bit).
#include <ISmmPlugin.h>
#include <stdio.h>
#include <link.h>
#include <string.h>
#include <stdint.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdlib.h>
#include <pthread.h>

class PatchVPhys : public ISmmPlugin
{
public:
	bool Load(PluginId id, ISmmAPI *ismm, char *error, size_t maxlen, bool late);
	bool Unload(char *error, size_t maxlen);
	const char *GetAuthor() { return "hack"; }
	const char *GetName() { return "patch-vphys"; }
	const char *GetDescription() { return "NULL guard for vphysics do_impact_of_two_objects"; }
	const char *GetURL() { return ""; }
	const char *GetLicense() { return "Public Domain"; }
	const char *GetVersion() { return "1.0.0"; }
	const char *GetDate() { return __DATE__; }
	const char *GetLogTag() { return "PVPHYS"; }
};

PatchVPhys g_Plugin;
PLUGIN_EXPOSE(PatchVPhys, g_Plugin);

// call find_pair_of_cores; mov ecx,eax; mov [ebp-0x70],eax; mov eax,[ebp+8]; movsd xmm1,[ecx+0x24]
static const unsigned char SIG[] = {0xe8,0,0,0,0, 0x89,0xc1, 0x89,0x45,0x90, 0x8b,0x45,0x08, 0xf2,0x0f,0x10,0x49,0x24};
static const unsigned char MASK[] = {1,0,0,0,0, 1,1, 1,1,1, 1,1,1, 1,1,1,1,1};

static unsigned char *g_site;
static volatile unsigned char g_force; // PVPHYS_TEST=1: simulate NULL from find_pair_of_cores
static volatile unsigned g_hits;      // times the NULL guard fired

static unsigned char g_orig[5];

struct Scan { unsigned char *hit; int count; };

static int Cb(struct dl_phdr_info *info, size_t, void *data)
{
	Scan *s = (Scan *)data;
	size_t n = strlen(info->dlpi_name);
	if (n < 15 || strcmp(info->dlpi_name + n - 15, "vphysics_srv.so") != 0)
		return 0;
	for (int i = 0; i < info->dlpi_phnum; i++)
	{
		const ElfW(Phdr) &p = info->dlpi_phdr[i];
		if (p.p_type != PT_LOAD || !(p.p_flags & PF_X))
			continue;
		unsigned char *b = (unsigned char *)(info->dlpi_addr + p.p_vaddr);
		for (size_t o = 0; o + sizeof(SIG) <= p.p_memsz; o++)
		{
			size_t k = 0;
			while (k < sizeof(SIG) && (!MASK[k] || b[o + k] == SIG[k])) k++;
			if (k == sizeof(SIG)) { s->hit = b + o; s->count++; }
		}
	}
	return 0;
}

static bool Protect(void *addr, int prot)
{
	long pg = sysconf(_SC_PAGESIZE);
	uintptr_t a = (uintptr_t)addr & ~(pg - 1);
	return mprotect((void *)a, (uintptr_t)addr + 5 - a, prot) == 0;
}

bool PatchVPhys::Load(PluginId id, ISmmAPI *ismm, char *error, size_t maxlen, bool late)
{
	PLUGIN_SAVEVARS();

	Scan s = {nullptr, 0};
	dl_iterate_phdr(Cb, &s);
	if (s.count != 1)
	{
		snprintf(error, maxlen, "vphysics signature matches=%d (expected 1); not patching", s.count);
		return false;
	}
	g_site = s.hit;

	unsigned char *stub = (unsigned char *)mmap(nullptr, 4096, PROT_READ | PROT_WRITE | PROT_EXEC,
		MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (stub == MAP_FAILED)
	{
		snprintf(error, maxlen, "mmap failed");
		return false;
	}
	uint32_t orig = (uint32_t)(g_site + 5) + *(int32_t *)(g_site + 1);
	unsigned char *p = stub;
	*p++ = 0xe8; *(int32_t *)p = (int32_t)(orig - (uint32_t)(p + 4)); p += 4; // call original
	*p++ = 0x80; *p++ = 0x3d; *(uint32_t *)p = (uint32_t)&g_force; p += 4; *p++ = 0; // cmp byte [g_force],0
	*p++ = 0x74; *p++ = 0x02; *p++ = 0x31; *p++ = 0xc0;                        // je +2; xor eax,eax
	*p++ = 0x85; *p++ = 0xc0;                                                  // test eax,eax
	*p++ = 0x75; *p++ = 0x0e;                                                  // jne ok
	*p++ = 0xff; *p++ = 0x05; *(uint32_t *)p = (uint32_t)&g_hits; p += 4;      // inc [g_hits]
	const unsigned char epi[] = {0x8d,0x65,0xf4, 0x5b,0x5e,0x5f,0x5d, 0xc3};   // NULL: leave function
	memcpy(p, epi, sizeof(epi)); p += sizeof(epi);
	*p++ = 0xe9; *(int32_t *)p = (int32_t)((uint32_t)(g_site + 5) - (uint32_t)(p + 4)); // ok: resume

	memcpy(g_orig, g_site, 5);
	if (!Protect(g_site, PROT_READ | PROT_WRITE | PROT_EXEC))
	{
		snprintf(error, maxlen, "mprotect failed");
		return false;
	}
	g_site[0] = 0xe9;
	*(int32_t *)(g_site + 1) = (int32_t)((uint32_t)stub - (uint32_t)(g_site + 5));
	Protect(g_site, PROT_READ | PROT_EXEC);

	if (getenv("PVPHYS_TEST"))
	{
		g_force = 1;
		META_CONPRINTF("[PVPHYS] patched vphysics call site at %p (test mode)\n", g_site);
		pthread_t t;
		pthread_create(&t, nullptr, [](void *) -> void * { unsigned l = 0; for (;;) { sleep(2); if (g_hits != l) { l = g_hits; printf("[PVPHYS] guard hits=%u\n", l); fflush(stdout); } } }, nullptr);
	}
	return true;
}

bool PatchVPhys::Unload(char *error, size_t maxlen)
{
	if (g_site && Protect(g_site, PROT_READ | PROT_WRITE | PROT_EXEC))
	{
		memcpy(g_site, g_orig, 5);
		Protect(g_site, PROT_READ | PROT_EXEC);
	}
	return true;
}

// Defined here instead of linking tier1 (which pulls libtier0 symbols not resolvable at dlopen).
InterfaceReg *InterfaceReg::s_pInterfaceRegs = nullptr;
InterfaceReg::InterfaceReg(InstantiateInterfaceFn fn, const char *pName) : m_CreateFn(fn), m_pName(pName)
{
	m_pNext = s_pInterfaceRegs;
	s_pInterfaceRegs = this;
}

extern "C" __attribute__((visibility("default"))) void *CreateInterface(const char *name, int *rc)
{
	for (InterfaceReg *r = InterfaceReg::s_pInterfaceRegs; r; r = r->m_pNext)
		if (!strcmp(r->m_pName, name)) { if (rc) *rc = 0; return r->m_CreateFn(); }
	if (rc) *rc = 1;
	return nullptr;
}
