#include "kernel/thread/threadqueue.h"
#include "kernel/debug.h"

void ThreadQueue::enqueue(Thread& thread) {
	kassert(thread.next == nullptr && tail != &thread);
	if (tail == nullptr) {
		head = &thread;
	} else {
		tail->next = &thread;
	}
	tail = &thread;
	++count;
}

Thread* ThreadQueue::dequeue() {
	Thread* thread = head;
	if (thread != nullptr) {
		head = thread->next;
		if (head == nullptr) {
			tail = nullptr;
		}
		thread->next = nullptr;
		--count;
	}
	return thread;
}

bool ThreadQueue::remove(Thread& thread) {
	Thread* previous = nullptr;
	for (Thread* current = head; current != nullptr; previous = current, current = current->next) {
		if (current != &thread) {
			continue;
		}
		(previous == nullptr ? head : previous->next) = thread.next;
		if (tail == &thread) {
			tail = previous;
		}
		thread.next = nullptr;
		--count;
		return true;
	}
	return false;
}
