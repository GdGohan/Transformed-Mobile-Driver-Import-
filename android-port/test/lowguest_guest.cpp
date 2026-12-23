// arm64_32 code for lowguest.cpp: 4-byte pointers, a table of pointers, floats, NEON and a call back to the host.
#include <arm_neon.h>
struct Node { Node* next; float v[4]; };
extern "C" __attribute__((section("__TEXT,__text"))) unsigned guest_main(Node* list, unsigned (*host)(unsigned, float))
{
	float32x4_t sum = vdupq_n_f32(0); unsigned n = 0;
	for (Node* p = list; p; p = p->next, ++n) sum = vaddq_f32(sum, vld1q_f32(p->v));
	return host(n * 100 + sizeof(void*) * 10 + sizeof(Node), vaddvq_f32(sum));
}
