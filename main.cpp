extern "C" {
#include "include/task.h"
}
#include <stdio.h>
#include <assert.h>
void test_task_struct() {
	task_t t;
	create_task(&t, 42, 5, 1000, NULL, NULL);
	assert(t.id == 42);
	assert(t.priority == 5);
	assert(t.timeout == 1000);
	assert(t.func == NULL);
	assert(t.arg == NULL);
	assert(t.status == TASK_PENDING);
	set_task_status(&t, TASK_RUNNING);
	assert(t.status == TASK_RUNNING);
	set_task_status(&t, TASK_COMPLETED);
	assert(t.status == TASK_COMPLETED);
	printf("task_t struct and helpers test passed.\n");
}

int main() {
	test_task_struct();
	return 0;
}
