// The debug heap's call stacks walk x86 frames: none on this build.
int SlGetCallStack(void**, int, int) { return 0; }
