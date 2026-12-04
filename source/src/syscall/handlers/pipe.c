#include <stddef.h>
#include <fcntl.h>

#include <scheduler/scheduler.h>

#include <process/process.h>

#include <filesystem/filesystem.h>

#include <syscall/handlers/pipe.h>

int64_t syscall_pipe(fd_t * _fds, int options) {
    process_t * current_process = scheduler_current_process();

    fd_t fds[2];

    fs_directory_entry_t * dirent = fs_make_anon_pipe();
    if (dirent == NULL) return -ENOTSUP;

    fds[0] = file_table_open(&current_process->file_table, dirent, O_WRONLY);
    fds[1] = file_table_open(&current_process->file_table, dirent, O_RDONLY);

    long copy_result = process_copy_to_user(
        current_process,
        _fds,
        fds,
        2 * sizeof(fd_t)
    );
    if (copy_result < 0) {
        return -EFAULT;
    }

    return 0;
}

