#include <scheduler/scheduler.h>

#include <pman/pman.h>

#include <pman/types.h>

#include <syscall/handlers/map.h>

void * syscall_map(fd_t fd, void * map_address, uint64_t size, uint64_t offset, map_options_t options) {
    if (size == 0) return NULL;

    process_t * current_process = scheduler_current_process();

    pman_context_t * context = current_process->paging_context;

    if (options & MAP_ANON) {
        pman_protection_flags_t prot = 0;
        if (options & MAP_WRITE) prot |= PMAN_WRITE;
        if (options & MAP_EXECUTE) prot |= PMAN_EXECUTE;

        pman_range_t * range = pman_add_anon_map(
            context,
            map_address,
            size,
            0,
            prot
        );

        void * vaddr = range->vaddr;

        pman_range_free(range);

        return vaddr;
    }
    else {
        fs_file_t * file = file_table_get(&current_process->file_table, fd);

        return file_map(file, context, map_address, size, offset);
    }
}
