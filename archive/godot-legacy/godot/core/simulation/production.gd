extends RefCounted

# Each physical workstation owns one absolute-time FIFO. Deliver every job
# at a timestamp before refilling, so chains do not depend on frame rate.
static func advance(queues: Dictionary,until: float,deliver: Callable,empty: Callable,refill: Callable):
	while true:
		var instant = until
		if refill.is_valid():
			for k in queues: instant = minf(instant,queues[k][0].end)
		var finished = null
		for k in queues:
			var queue = queues[k]
			while queue and queue[0].end<=instant: deliver.call(queue.pop_front())
			if not queue:
				if finished==null: finished = []
				finished.append(k)
		if finished:
			for k in finished:
				queues.erase(k)
				empty.call(k)
		if refill.is_valid(): refill.call(instant)
		if instant==until: return

static func retime(queue: Array,start: float,powered: bool):
	if powered==queue.back().powered: return
	for job in queue:
		if not job.has('powered'):
			start = job.end
			continue
		# All remaining deadlines scale from the same power-change instant.
		job.end = start+(job.end-start)*(.5 if powered else 2.)
		job.powered = powered
