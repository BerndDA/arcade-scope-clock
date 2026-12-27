-- A ghost sneaks up behind the second hand and scares it: it runs twice round, turns and scares back
local x, y, right = 0, 0, true
local scared, back, answered

function update(dt)
  local gap = 0.45
  if t < 2.6 then gap = 0.45 + 1.5 * (1 - smooth(t / 2.6)) end
  if t >= 2.6 and not scared then scared = true; sound("die") end
  if t >= 2.6 and t < 5.4 then set(SECOND, 2 * TAU * smooth((t - 2.6) / 2.8)) end
  if t >= 5.4 and not back then back = true; set(SECOND, 0) end
  if t >= 5.4 and t < 6.1 then push(SECOND, -0.38 * smooth((t - 5.4) / 0.2)) end
  if t >= 6.1 and not answered then answered = true; release(SECOND); sound("shot") end
  local a = (t < 5.4 and angle(SECOND) or true_angle(SECOND)) - gap
  local r = length(SECOND) * 0.86 + (t > 5.6 and (t - 5.6) * 1.1 or 0)
  x, y = sin(a) * r, cos(a) * r + 0.012 * sin(t * 5)
  if t < 5.5 then right = cos(a) >= 0 else right = cos(a) <= 0 end   -- it looks at the hand, later away
  if t >= 7.4 then finish() end
end

function draw()
  if t < 6.9 then item(x, y, 1.207 * (0.3 + 0.7 * smooth(t / 0.8)), right, "ghost") end
end
