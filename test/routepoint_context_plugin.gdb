set pagination off
set confirm off
set breakpoint pending on
set debuginfod enabled off
break finish_context_probe
run
bt 8
if failures != 0
 quit 1
end
quit 0
