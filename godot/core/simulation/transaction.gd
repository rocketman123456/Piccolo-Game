extends RefCounted

static func valid(amounts: Dictionary) -> bool:
	for id in amounts:
		if not amounts[id] is int or amounts[id]<0: return false
	return true

static func can_pay(cost: Dictionary,count: Callable) -> bool:
	if not valid(cost): return false
	for id in cost:
		if cost[id] and count.call(id)<cost[id]: return false
	return true

# Adapters check capacity and world constraints first. Commit callbacks must
# be synchronous, infallible mutations; outputs cannot fund their own inputs.
static func exchange(cost: Dictionary,output: Dictionary,count: Callable,debit: Callable,credit: Callable) -> bool:
	if not valid(output) or not can_pay(cost,count): return false
	commit(cost,debit)
	commit(output,credit)
	return true

# A quoted batch has already checked total stock, fuel and queue capacity.
static func commit(amounts: Dictionary,apply: Callable,batches: int=1):
	for id in amounts:
		if amounts[id]: apply.call(id,amounts[id]*batches)
