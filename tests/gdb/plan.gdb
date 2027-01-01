# A plan as EXPLAIN shows it, and one of its steps alone.
break smollergraph::Run
run
print plan
print plan.steps[1]
kill
