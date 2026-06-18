#include <gtest/gtest.h>

#include "order_book.h"

namespace {

Order make_limit(uint64_t id, Side side, int64_t price, uint32_t qty) {
    Order order;
    order.order_id = id;
    order.symbol = "RELIANCE";
    order.side = side;
    order.type = Type::LIMIT;
    order.price = price;
    order.quantity = qty;
    return order;
}

void assert_invariants(const OrderBook& book) {
    EXPECT_TRUE(book.check_invariants());
}

}  // namespace

TEST(CancelTest, CancelExistingOrder) {
    OrderBook book("RELIANCE");

    Order buy = make_limit(1, Side::BUY, 50000, 100);
    book.add_order(buy);
    assert_invariants(book);

    EXPECT_TRUE(book.cancel_order(1));
    assert_invariants(book);
    EXPECT_TRUE(book.is_empty());
}

TEST(CancelTest, CancelNonExistentOrder) {
    OrderBook book("RELIANCE");
    EXPECT_FALSE(book.cancel_order(99999));
    assert_invariants(book);
}

TEST(CancelTest, CancelAlreadyFilledOrder) {
    OrderBook book("RELIANCE");

    Order sell = make_limit(1, Side::SELL, 50000, 100);
    book.add_order(sell);
    book.add_order(make_limit(2, Side::BUY, 50000, 100));
    assert_invariants(book);

    EXPECT_FALSE(book.cancel_order(1));
    EXPECT_TRUE(book.is_empty());
}
