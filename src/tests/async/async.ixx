module;

export module shion.tests:async;

import :suite;

namespace shion::tests
{

bool async_void(test& t);
bool async_value(test &t);
bool async_reference(test &t);
bool async_thread(test &t);
auto async_await(test &t) -> async<bool>;
bool async_dangling(test &t);
bool async_move(test& t);
bool async_callback_move(test& t);
bool async_destruction(test& t);

bool promise_value(test& t);
bool promise_await(test& t);
bool promise_lifetime(test& t);
auto promise_cancel(test& t) -> async<bool>;

auto task_completed(test &t) -> async<bool>;
auto task_await(test &t) -> async<bool>;
auto task_is_eager(test &t) -> async<bool>;
auto task_lifetime(test &t) -> async<bool>;
auto task_reawait(test &t) -> async<bool>;
auto task_awaitqueue(test &t) -> async<bool>;
auto task_race(test &t) -> async<bool>;
auto task_abandon(test &t) -> async<bool>;

auto shared_task_copy(test &t) -> async<bool>;
auto shared_task_refcount(test &t) -> async<bool>;

}
