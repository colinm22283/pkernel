#include <fcntl.h>

#include <filesystem/file.h>

#include <filesystem/superblock.h>

#include <util/heap/heap.h>

#include <debug/printf.h>

#include <sys/debug/print.h>

fs_file_t * file_alloc(void) {
    return heap_alloc(sizeof(fs_file_t));
}

int file_init(fs_file_t * file, fs_directory_entry_t * dirent, int options) {
    if (dirent->type == FS_DIRECTORY && (options & O_WR)) return ERROR_IS_DIR;

    file->references = 1;

    file->dirent = dirent;
    file->options = options;
    file->offset = 0;

    if (dirent->type == FS_DIRECTORY) {
        file->current_node = file->dirent->head.next;
    }

    return 0;
}

int file_clone(fs_file_t * dst, fs_file_t * src) {
    dst->dirent = src->dirent;

    dst->options = src->options;
    dst->offset = src->offset;

    dst->references = 1;

    fs_directory_entry_add_reference(dst->dirent);

    if (dst->dirent->type == FS_DIRECTORY) {
        dst->current_node = dst->dirent->head.next;
    }

    return 0;
}

void file_add_ref(fs_file_t * file) {
    file->references++;
}

int64_t file_read(fs_file_t * file, char * buffer, uint64_t size) {
    if (!(file->options & O_RD)) return -EINVAL;

    if (file->dirent->type == FS_DIRECTORY) return -EISDIR;

    uint64_t amount_read;

    if (file->dirent->type == FS_PIPE) {
        int result = pipe_read(file->dirent, buffer, size, 0, &amount_read);

        if (result < 0) return result;
        else return (int64_t) amount_read;
    }

    if (file->dirent->type == FS_SOCKET) {
        int result = socket_read(file->dirent->socket, buffer, size, &amount_read);

        if (result < 0) return result;
        else return (int64_t) amount_read;
    }

    int result = file->dirent->superblock->superblock_ops->read(file->dirent, buffer, size, file->offset, &amount_read);
    file->offset += amount_read;

    if (result != 0) return result;

    return (int64_t) amount_read;
}

int64_t file_write(fs_file_t * file, const char * buffer, uint64_t size) {
    if (!(file->options & O_WR)) return -EINVAL;

    switch (file->dirent->type) {
        case FS_REGULAR:
        case FS_DEVICE: {
            uint64_t amount_written;

            int result = file->dirent->superblock->superblock_ops->write(file->dirent, buffer, size, file->offset, &amount_written);
            file->offset += amount_written;

            if (result != ERROR_OK) return result;

            return (int64_t) amount_written;
        } break;

        case FS_DIRECTORY: {
            return ERROR_IS_DIR;
        } break;

        case FS_PIPE: {
            uint64_t amount_written;

            int result = pipe_write(file->dirent, buffer, size, 0, &amount_written);

            if (result != ERROR_OK) return result;

            return (int64_t) amount_written;
        } break;

        case FS_SOCKET: {
            uint64_t amount_written;

            int result = socket_write(file->dirent->socket, buffer, size, &amount_written);

            if (result != ERROR_OK) return result;

            return (int64_t) amount_written;
        } break;
    }

    return -ENOTSUP;
}

void * file_map(fs_file_t * file, pman_context_t * context, void * map_addr, uint64_t size, uint64_t offset) {
    switch (file->dirent->type) {
        case FS_DEVICE: {
            device_t * device = file->dirent->device;

            switch (device->type) {
                case DT_CHARACTER: {
                    return device->char_ops.map(device, context, file->options & O_WR ? PMAN_WRITE : 0, map_addr, size, offset);
                } break;

                default: return NULL;
            }
        } break;

        default: {
            return NULL;
        } break;
    }
}

void file_close(fs_file_t * file) {
    file->references--;

    if (file->references == 0) {
        fs_directory_entry_release(file->dirent);

        heap_free(file);
    }
}

int file_readdir(fs_file_t * file, struct dirent * entry, size_t buffer_size) {
    if (!(file->options & O_RD)) return -EINVAL;

    if (file->dirent->type != FS_DIRECTORY) return -ENOTDIR;

    if (file->current_node == &file->dirent->tail) return 0;

    size_t name_length = strlen(file->current_node->name);
    size_t entry_length = sizeof(struct dirent) + name_length + 1;

    if (entry_length > buffer_size) return -ERANGE;

    fs_directory_entry_t * dirent = fs_directory_node_enter(file->dirent, file->current_node);

    entry->d_type = dirent->type;
    entry->d_size = entry_length;
    entry->d_ino  = 0; // TODO: implement inode numbers

    fs_directory_entry_release(dirent);

    strcpy(entry->d_name, file->current_node->name);

    file->current_node = file->current_node->next;

    return 1;
}

