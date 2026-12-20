raise "Unexpected sprintf result" unless sprintf("%d", 42) == "42"

int_min = -2147483648
raise "Unexpected 32-bit integer minimum" unless int_min == -2147483647 - 1

values = [6, 7, 8]
raise "Unexpected Array slice" unless values[1..2] == [7, 8]

case values
in [left, right, _]
  raise "Unexpected Array pattern values" unless left * right == 42
else
  raise "Array pattern did not match"
end

options = { width: 6, height: 7 }
case options
in { width:, height: }
  raise "Unexpected Hash pattern values" unless width * height == 42
else
  raise "Hash pattern did not match"
end

raise "Hash#fetch did not find width" unless options.fetch(:width, 0) == 6
raise "Hash#fetch did not return the default" unless options.fetch(:depth, 1) == 1

def expect_missing
  yield
  false
rescue NoMethodError
  true
end

raise "p was available" unless expect_missing { p 42 }
raise "print was available" unless expect_missing { print 42 }
raise "puts was available" unless expect_missing { puts 42 }
raise "printf was available" unless expect_missing { printf "%d", 42 }
