#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "task_traits.hpp"

namespace
{
struct DummyPureTask {};

struct DummyPubSubTask
{
    static constexpr std::array<CyphalPortID, 2> subscriptions{7509, 1000};
    static constexpr std::array<CyphalPortID, 1> publications{2000};
};

struct DummyOverlapTask
{
    static constexpr std::array<CyphalPortID, 2> subscriptions{1000, 500}; // overlaps on 1000
    static constexpr std::array<CyphalPortID, 1> servers{430};
    static constexpr std::array<CyphalPortID, 1> clients{435};
};

static_assert(!HasSubscriptions<DummyPureTask>);
static_assert(HasSubscriptions<DummyPubSubTask>);
static_assert(HasPublications<DummyPubSubTask>);
static_assert(!HasClients<DummyPubSubTask>);

// Deduplication + sorting verification
constexpr auto test_subs = collectUniquePorts<PortRole::Subscription, DummyPureTask, DummyPubSubTask, DummyOverlapTask>();
static_assert(test_subs.size() == 3);
static_assert(test_subs[0] == 500);
static_assert(test_subs[1] == 1000);
static_assert(test_subs[2] == 7509);

constexpr auto test_pubs = collectUniquePorts<PortRole::Publication, DummyPureTask, DummyPubSubTask, DummyOverlapTask>();
static_assert(test_pubs.size() == 1);
static_assert(test_pubs[0] == 2000);

constexpr auto test_empty = collectUniquePorts<PortRole::Client, DummyPureTask, DummyPubSubTask>();
static_assert(test_empty.empty());

// NodePortView span construction verification
constexpr NodePortView test_view{
    makePortSpan(test_subs),
    makePortSpan(test_pubs),
    makePortSpan(test_empty),
    {}
};
static_assert(test_view.subscriptions.size() == 3);
static_assert(test_view.clients.empty());
static_assert(containsPort(test_view.subscriptions, 1000));
static_assert(!containsPort(test_view.subscriptions, 9999));
}