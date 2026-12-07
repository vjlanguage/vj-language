const std = @import("std");

const input_name = "vj-cpp-header-inputs.cpp";
const graph_name = "vj-cpp-header-inputs";
const namespace_name = "vj-cpp-include-namespace";

fn graphInput(b: *std.Build) std.Build.LazyPath {
    if (b.named_lazy_paths.get(graph_name)) |input| return input;
    // Configuration must observe current bytes, rather than a cached Run
    // keyed only by include-directory names. Clang still owns per-TU reuse.
    const result = std.process.run(b.allocator, b.graph.io, .{
        .argv = &.{ "python3", "scripts/build/tooling/cpp_header_inputs.py", "include", "src", "engine/cpp", "engine/cpp/include", "third_party" },
    }) catch @panic("project C++ header input acquisition failed");
    defer b.allocator.free(result.stdout);
    defer b.allocator.free(result.stderr);
    if (switch (result.term) {
        .exited => |code| code != 0,
        else => true,
    }) {
        std.debug.print("project C++ header inputs: {s}\n", .{result.stderr});
        @panic("project C++ header inputs are unavailable");
    }
    const value = std.mem.trim(u8, result.stdout, " \t\r\n");
    if (value.len != 129 or value[64] != ' ' or
        std.mem.indexOfNone(u8, value[0..64], "0123456789abcdef") != null or
        std.mem.indexOfNone(u8, value[65..129], "0123456789abcdef") != null)
        @panic("project C++ header input digest is malformed");
    const input = b.addWriteFiles().add(input_name, b.fmt("// Project C++ include inputs: {s}\nstatic_assert(true, \"project C++ header inputs\");\n", .{value[0..64]}));
    // Keep namespace and content in separate producers: content-only edits
    // must not change the per-TU include arguments of unrelated sources.
    const lookup = b.addWriteFiles();
    _ = lookup.add(".vj-build-include-namespace", value[65..129]);
    const empty = b.addWriteFiles().addCopyDirectory(lookup.getDirectory(), b.fmt("include-{s}", .{value[65..129]}), .{ .include_extensions = &.{} });
    b.addNamedLazyPath(namespace_name, empty);
    b.addNamedLazyPath(graph_name, input);
    return input;
}

pub fn bind(b: *std.Build, configured: *std.Build.Step.Compile) void {
    var seen = std.AutoHashMap(*std.Build.Step.Compile, void).init(b.allocator);
    defer seen.deinit();
    bindModule(b, configured, &seen);
}

fn isCpp(name: []const u8) bool {
    const extension = std.fs.path.extension(name);
    return std.mem.eql(u8, extension, ".cpp") or std.mem.eql(u8, extension, ".cc") or
        std.mem.eql(u8, extension, ".cxx") or std.mem.eql(u8, extension, ".C") or
        std.mem.eql(u8, extension, ".c++");
}

fn bindModule(b: *std.Build, configured: *std.Build.Step.Compile, seen: *std.AutoHashMap(*std.Build.Step.Compile, void)) void {
    const entry = seen.getOrPut(configured) catch @panic("C++ input graph allocation failed");
    if (entry.found_existing) return;
    var has_cpp = false;
    for (configured.root_module.link_objects.items) |object| switch (object) {
        .c_source_file => |source| {
            const name = source.file.getDisplayName();
            if (std.mem.endsWith(u8, name, input_name)) return;
            if (if (source.language) |language| language == .cpp or language == .objective_cpp else isCpp(name)) has_cpp = true;
        },
        .c_source_files => |sources| {
            if (sources.language) |language| {
                if (language == .cpp or language == .objective_cpp) has_cpp = true;
            } else for (sources.files) |name| if (isCpp(name)) {
                has_cpp = true;
            };
        },
        else => {},
    };
    if (has_cpp) {
        configured.root_module.addCSourceFile(.{ .file = graphInput(b), .flags = &.{}, .language = .cpp });
        configured.root_module.addIncludePath(b.named_lazy_paths.get(namespace_name).?);
    }
    for (configured.root_module.link_objects.items) |object| switch (object) {
        .other_step => |dependency| bindModule(b, dependency, seen),
        else => {},
    };
}
