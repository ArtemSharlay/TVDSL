.class public final Main
.super java/lang/Object

.method public <init>()V
  .limit stack 1
  .limit locals 1
  aload_0
  invokespecial java/lang/Object/<init>()V
  return
.end method

.method public static test_assert()I
  .limit stack 128
  .limit locals 256
  ldc 1
  ldc 2
  if_icmpeq contract_ok_1
  goto contract_fail_2
contract_fail_2:
  new java/lang/IllegalStateException
  dup
  ldc "assertion failed"
  invokespecial java/lang/IllegalStateException/<init>(Ljava/lang/String;)V
  athrow
contract_ok_1:
  ldc 7
  istore 0
  iload 0
  ireturn
.end method

.method public static test_assume()I
  .limit stack 128
  .limit locals 256
  ldc 1
  ldc 1
  if_icmpeq contract_ok_1
  goto contract_fail_2
contract_fail_2:
  new java/lang/IllegalStateException
  dup
  ldc "assumption failed"
  invokespecial java/lang/IllegalStateException/<init>(Ljava/lang/String;)V
  athrow
contract_ok_1:
  ldc 9
  istore 0
  iload 0
  ireturn
.end method

.method public static main([Ljava/lang/String;)V
  .limit stack 16
  .limit locals 6
  aload_0
  arraylength
  ldc 0
  if_icmpeq run_args_ok
  new java/lang/IllegalArgumentException
  dup
  ldc "Wrong number of arguments"
  invokespecial java/lang/IllegalArgumentException/<init>(Ljava/lang/String;)V
  athrow
run_args_ok:
  invokestatic Main/test_assume()I
  getstatic java/lang/System/out Ljava/io/PrintStream;
  swap
  invokevirtual java/io/PrintStream/println(I)V
  return
.end method

