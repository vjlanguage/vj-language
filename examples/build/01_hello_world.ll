; ModuleID = 'examples/basic/01_hello_world.vj'
source_filename = "examples/basic/01_hello_world.vj"
target triple = "x86_64-apple-darwin24.6.0"

@str = private unnamed_addr constant [10 x i8] c"Developer\00", align 1
@str.1 = private unnamed_addr constant [10 x i8] c"Welcome, \00", align 1
@str.2 = private unnamed_addr constant [2 x i8] c"!\00", align 1

define void @main() {
entry:
  %name = alloca ptr, align 8
  store ptr @str, ptr %name, align 8
  %"%t0" = load ptr, ptr %name, align 8
  %"%t1" = add ptr @str.1, %"%t0"
  %"%t2" = add ptr %"%t1", @str.2
  ret void
}
