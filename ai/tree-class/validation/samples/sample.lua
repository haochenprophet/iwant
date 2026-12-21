-- lua demo
local M = {}
function M.add(a, b)
  local sum = a + b
  if sum > 10 then
    return sum
  else
    return 0
  end
end
for i = 1, 3 do
  print(i)
end
return M
