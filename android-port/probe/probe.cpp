// Does clang give Windows x86 layouts (4-byte pointers) while emitting A64 code?
typedef __SIZE_TYPE__ size_t;
struct Node { virtual ~Node(); virtual int Update(float dt); Node* next; long count; const char* name; float m[4]; };
static_assert(sizeof(void*) == 4, "pointer"); static_assert(sizeof(long) == 4, "long");
static_assert(sizeof(wchar_t) == 2, "wchar_t"); static_assert(sizeof(Node) == 32, "layout");
static_assert(alignof(double) == 8, "double");
extern "C" void* host_alloc(size_t);
Node* g_head;
__attribute__((visibility("default"))) extern "C" int probe_run(int n) {
  int total = 0;
  for (Node* p = g_head; p; p = p->next) total += p->Update(0.5f) + n;
  g_head = static_cast<Node*>(host_alloc(sizeof(Node)));
  return total;
}
