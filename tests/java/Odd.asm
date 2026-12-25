;; Subroutines (what finally was compiled to), wide variables, far jumps and the stack's stranger moves
.class Odd

.method show (I)V 3 1
	getstatic java/lang/System.out Ljava/io/PrintStream;
	iload 0
	invokevirtual java/io/PrintStream.println (I)V
	return
.end

;; A finally of the old kind, run on the way out and for an exception, with a subroutine inside it
.method finally (I)I 4 5
from:
	iload 0
	ifeq calm
	aconst_null
	athrow
calm:
	bipush 20
	istore 1
to:
	jsr last
	iload 1
	ireturn
any:
	astore 2
	jsr last
	bipush -7
	ireturn
last:
	astore 3
	bipush 1
	invokestatic Odd.show (I)V
	jsr_w inner
	iinc 1 1
	ret 3
inner:
	astore 4
	bipush 2
	invokestatic Odd.show (I)V
	ret 4
.catch from to any java/lang/NullPointerException
.end

.method wides ()I 6 400
	sipush 30000
	wide istore 300
	wide iinc 300 -29000
	wide iload 300
	i2l
	wide lstore 398
	wide lload 398
	lconst_1
	ladd
	l2i
	goto_w far
back:
	ireturn
far:
	iconst_5
	iadd
	goto back
.end

.method moves ()V 10 0
	;; 1 2 with swap
	iconst_1
	iconst_2
	swap
	invokestatic Odd.show (I)V
	invokestatic Odd.show (I)V
	;; dup_x1, dup_x2
	iconst_3
	iconst_4
	dup_x1
	invokestatic Odd.show (I)V
	invokestatic Odd.show (I)V
	invokestatic Odd.show (I)V
	iconst_1
	iconst_2
	iconst_3
	dup_x2
	invokestatic Odd.show (I)V
	invokestatic Odd.show (I)V
	invokestatic Odd.show (I)V
	invokestatic Odd.show (I)V
	;; dup2_x1 and dup2_x2 of two single ones over one and two
	iconst_1
	iconst_2
	iconst_3
	dup2_x1
	invokestatic Odd.show (I)V
	invokestatic Odd.show (I)V
	invokestatic Odd.show (I)V
	invokestatic Odd.show (I)V
	invokestatic Odd.show (I)V
	iconst_1
	iconst_2
	iconst_3
	iconst_4
	dup2_x2
	invokestatic Odd.show (I)V
	invokestatic Odd.show (I)V
	invokestatic Odd.show (I)V
	invokestatic Odd.show (I)V
	invokestatic Odd.show (I)V
	invokestatic Odd.show (I)V
	iconst_1
	iconst_2
	pop2
	nop
	return
.end

;; A subroutine called in a loop, a different way back each time
.method loops ()I 2 3
	iconst_0
	istore 0
	iconst_0
	istore 1
again:
	jsr more
	iinc 0 1
	iload 0
	bipush 100
	if_icmplt again
	jsr more
	iload 1
	ireturn
more:
	astore 2
	iload 1
	iload 0
	iadd
	istore 1
	ret 2
.end

.method main ([Ljava/lang/String;)V 2 1
	iconst_0
	invokestatic Odd.finally (I)I
	invokestatic Odd.show (I)V
	iconst_1
	invokestatic Odd.finally (I)I
	invokestatic Odd.show (I)V
	invokestatic Odd.wides ()I
	invokestatic Odd.show (I)V
	invokestatic Odd.moves ()V
	invokestatic Odd.loops ()I
	invokestatic Odd.show (I)V
	return
.end
