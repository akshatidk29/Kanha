int main(void) {
    // Force a user-mode read at the intentionally unmapped virtual address 0.
    __asm__ volatile("movl 0, %%eax" ::: "eax", "memory");
    return 1;
}
