#include "./gdt/gdt.h"
#include "./graphics/graphics.h"
#include "./mm/pmm.h"
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <limine.h>
#include "./terminal/terminal.h"
#include "./idt/idt.h"
#include "./mm/vmm.h"
#include "./pic/pic.h"
#include "./devices/pit/pit.h"
#include "./lapic/lapic.h"
#include "mm/valloc/valloc.h"
#include "./kstd/kstd.h"
#include "./lapic/lapic_timer.h"
#include "./cpu/cpuid.h"
#include "./devices/tsc/tsc.h"
#include "./timer/timer.h"
#include "./cpu/context/context.h"
#include "./keyboard/keyboard.h"
#include "./mouse/mouse.h"
#include "kmalloc/kmalloc.h"
#include "kstd/memory.h"
#include "timer/timer.h"
#include "sched/sched.h"
#include "sys/panic.h"
#include "ipc/ipc.h"
// Set the base revision to 6, this is recommended as this is the latest
// base revision described by the Limine boot protocol specification.
// See specification for further info.
// The Limine requests can be placed anywhere, but it is important that
// the compiler does not optimise them away, so, usually, they should
// be made volatile or equivalent, _and_ they should be accessed at least
// once or marked as used with the "used" attribute as done here.
// Finally, define the start and end markers for the Limine requests.
// These can also be moved anywhere, to any .c file, as seen fit.
// Halt and catch fire function.


#define STACK_SIZE 4096
static void hcf(void) {
	for (;;) {
#if defined (__x86_64__)
		asm ("sti;hlt");
#elif defined (__aarch64__) || defined (__riscv)
		asm ("wfi");
#elif defined (__loongarch64)
		asm ("idle 0");
#endif
	}
}



void syscall_test(void) {
    char buf = 0;                   // Actual char variable, not an uninitialized pointer
    uint64_t syscall_num = 2;
    uint64_t fd = 0;
    register int64_t status asm("r10");
    register uint64_t ch asm("r11");

    asm volatile (
        "int $0x80"
        : "+a" (syscall_num),       // rax = 2 on entry
          "=r" (status),            // r10 = frame->r10 (return status)
          "=r" (ch)                 // r11 = frame->r11 (byte read)
        : "D" (fd)                  // rdi = 0 (file descriptor 0)
        : "memory"
    );

    if (status >= 0) {
        buf = (char)ch;
        write_char(buf);            // Only print if read succeeded
    }

    // If running in ring 0 (kernel thread), sti; hlt is fine:
    for (;;) {
        __asm__ volatile("sti; hlt");
    }

    // (Note: If running in ring 3 user space, replace the loop above with syscall 1 to exit!)
}


extern uint64_t rust_test(void);
// The following will be our kernel's entry point.
// If renaming kmain() to something else, make sure to change the
// linker script accordingly.
void kmain(void) {

	graphics_init();
	terminal_init(true);
	print("Welcome to NOT OS, which is an OS\n");
	print("Initilazing GDT...\n");
	init_gdt();
	print("Initializng IDT...\n");
	idt_init();
	init_pmm();
	print("PMM init\n");
	if (graphics_virtio_gpu_init()) {
		print("VirtIO GPU display path ready\n");
		graphics_fpscounter_present();
	} else {
		print("VirtIO GPU unavailable; using Limine framebuffer\n");
	}
	valloc_init();
	print("Valloc init\n");
	lapic_init();
	lapic_timer_init();
	print("Lapic init\n");
	init_tsc();
	print("TSC timer init\n");
	if (!ps2_keyboard_init()) {
		kernel_panic("Failed to initalize PS/2 keyboard driver",0x3);
	}
	print("PS/2 keyboard IRQ ready\n");
	if (!ps2_mouse_init()) {
		print("PS/2 mouse unavailable; keyboard controls still work\n");
	} else {
		print("PS/2 mouse IRQ ready\n");
	}
	__asm__ volatile("sti"); //After enabling the LAPIC and timer subsystem, This would be a great time to set interrupts
				 //

	if(rust_test() != 0xDEADBEEF){
		kernel_panic("Interop with other language(s) is unsafe",0x2);
	}
	//I wrapped this in its own scope because the name mem is a common name, to avoid variable naming collisions
	{
		char* mem = (char*)kmalloc(16);
		memset(mem,0,16);
		for(size_t i = 0; i < 16; i++){
			if(mem[i] != 0){
				kernel_panic("The kernel allocator is broken",0x4);
			}
		}
		kfree((void*)mem);
	}
	struct thread *t = thread_create(syscall_test,read_cr3(),false,0);
	struct file_buffer* buffer = create_file_buffer();
	struct file_handle* whandle = create_file_handle(buffer,WRITER,0);
	struct file_handle* rhandle = create_file_handle(buffer,READER,(t->tid));
	t->file_descs[0] = rhandle;
	char ch = 'a';
	write_c(&ch,whandle,0);
	if(!t){
		kernel_panic("test failed, thread creation failed",0x4);
	}
	print("Done\n");
	sched_init();
	sched_add_thread(t);
	sched_start();
}
