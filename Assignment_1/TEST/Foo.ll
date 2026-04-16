define i32 @foo(i32 %x, i32 %b) {
  ; algebraic identity: x + 0 => x
  %1 = add i32 %x, 0
  ; algebraic identity: x * 1 => x
  %2 = mul i32 %1, 1
  ; strength reduction: x * 8 => x << 3
  %3 = mul i32 %2, 8
  ; strength reduction: x * 15 => (x << 4) - x
  %4 = mul i32 %x, 15
  ; strength reduction: x / 8 => x >> 3
  %5 = sdiv i32 %x, 8
  ; multi instruction: a = b + 1
  %6 = add i32 %b, 1
  ; multi instruction: c = a - 1 => c = b
  %7 = sub i32 %6, 1
  ; istruzione non ottimizzabile, rimane
  %8 = add i32 %7, %5
  ret i32 %8
}