.class public final Main
.super java/lang/Object

.method public <init>()V
  .limit stack 1
  .limit locals 1
  aload_0
  invokespecial java/lang/Object/<init>()V
  return
.end method

.method public static main(I)I
  .limit stack 128
  .limit locals 256
  iload 0
  ldc 1
  if_icmple if_yes_1
  goto if_no_2
if_yes_1:
  ldc 1
  istore 1
  goto if_end_3
if_no_2:
  iload 0
  iload 0
  ldc 1
  isub
  invokestatic Main/main(I)I
  imul
  istore 1
if_end_3:
  iload 1
  ireturn
.end method

.method public static main([Ljava/lang/String;)V
  .limit stack 16
  .limit locals 7
  aload_0
  arraylength
  ldc 1
  if_icmpeq run_args_ok
  new java/lang/IllegalArgumentException
  dup
  ldc "Wrong number of arguments"
  invokespecial java/lang/IllegalArgumentException/<init>(Ljava/lang/String;)V
  athrow
run_args_ok:
  aload_0
  ldc 0
  aaload
  invokestatic java/lang/Integer/parseInt(Ljava/lang/String;)I
  istore 1
  iload 1
  invokestatic Main/main(I)I
  getstatic java/lang/System/out Ljava/io/PrintStream;
  swap
  invokevirtual java/io/PrintStream/println(I)V
  return
.end method

