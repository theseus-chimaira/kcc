	.text
	.globl	memcmp
; Unsigned 9-bit comparison. Return -1/0/+1, no stack.
; AC1 and AC2 remain canonical local byte pointers. At equal word
; boundaries skip complete equal words, then compare bytes in order.
; AC7 selects the byte-only loop for unequal pointer left halves.
; Equal halves permit peeling to the canonical word boundary; testing
; the full half preserves the original P/S/I/X restrictions.
memcmp:
	jumpe	3,memcmp_v2_equal
	movei	7,memcmp_v2_byte
	move	4,1
	xor	4,2
	tlne	4,0777777
	jrst	memcmp_v2_byte
	movei	7,memcmp_v2_check
memcmp_v2_check:
	caige	3,4
	jrst	memcmp_v2_byte
	hlrz	4,1
	caie	4,0331100
	jrst	memcmp_v2_byte
memcmp_v2_word:
	hrrz	4,1
	move	4,(4)
	hrrz	5,2
	came	4,(5)
	jrst	memcmp_v2_byte
	addi	1,1
	addi	2,1
	subi	3,4
	jumpe	3,memcmp_v2_equal
	cail	3,4
	jrst	memcmp_v2_word
memcmp_v2_byte:
	ldb	4,1
	ldb	5,2
	camn	4,5
	jrst	memcmp_v2_next
	seto	1,
	caml	4,5
	movei	1,1
	popj	17,
memcmp_v2_next:
	ibp	1
	ibp	2
	sojn	3,(7)
memcmp_v2_equal:
	setz	1,
	popj	17,
