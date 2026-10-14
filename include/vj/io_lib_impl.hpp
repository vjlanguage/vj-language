#pragma once

#include "vj/io_lib.hpp"

namespace vj::stdlib {

#define VJ_IO_IMPL_DECL(name) VjValue name##_impl(VjVM* vm, VjValue* args, int arg_count);
VJ_IO_IMPL_DECL(vj_io_print)
VJ_IO_IMPL_DECL(vj_io_println)
VJ_IO_IMPL_DECL(vj_io_input)
VJ_IO_IMPL_DECL(vj_io_eprint)
VJ_IO_IMPL_DECL(vj_io_eprintln)
VJ_IO_IMPL_DECL(vj_io_open)
VJ_IO_IMPL_DECL(vj_io_close)
VJ_IO_IMPL_DECL(vj_io_read)
VJ_IO_IMPL_DECL(vj_io_readLine)
VJ_IO_IMPL_DECL(vj_io_readAll)
VJ_IO_IMPL_DECL(vj_io_write)
VJ_IO_IMPL_DECL(vj_io_writeLine)
VJ_IO_IMPL_DECL(vj_io_flush)
VJ_IO_IMPL_DECL(vj_io_seek)
VJ_IO_IMPL_DECL(vj_io_tell)
VJ_IO_IMPL_DECL(vj_io_eof)
VJ_IO_IMPL_DECL(vj_io_exists)
VJ_IO_IMPL_DECL(vj_io_isDir)
VJ_IO_IMPL_DECL(vj_io_mkdir)
VJ_IO_IMPL_DECL(vj_io_remove)
VJ_IO_IMPL_DECL(vj_io_rename)
VJ_IO_IMPL_DECL(vj_io_listDir)
VJ_IO_IMPL_DECL(vj_io_cwd)
VJ_IO_IMPL_DECL(vj_io_chdir)
#undef VJ_IO_IMPL_DECL

} // namespace vj::stdlib
