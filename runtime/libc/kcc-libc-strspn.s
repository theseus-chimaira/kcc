; PDP-6-compatible strspn, 9-bit unsigned C characters.
; AC1 = string, AC2 = accepted character set; return count in AC1.
; Count checked characters without subtracting PDP-10 byte pointers.
; This works across word boundaries and avoids pointer arithmetic helpers.
; No stack or writable data; clobbers AC1, AC3-AC7.
	.text
	.globl	strspn
strspn:
	move	3,1
	setz	1,
strspn_scan:
	ldb	5,3
	jumpe	5,strspn_done
	move	6,2
strspn_set:
	ldb	7,6
	jumpe	7,strspn_done
	camn	5,7
	jrst	strspn_next
	ibp	6
	jrst	strspn_set
strspn_next:
	ibp	3
	aoja	1,strspn_scan
strspn_done:
	popj	17,
