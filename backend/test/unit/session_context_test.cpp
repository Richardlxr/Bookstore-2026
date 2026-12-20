#include "bookstore/session_context.h"
#include "bookstore/types.h"
#include "error/error.h"
#include <gtest/gtest.h>
#include <optional>

using namespace bookstore;

class SessionContextTest : public ::testing::Test {
protected:
    SessionContext session_context_;
};

// ==================== 初始状态 ====================

TEST_F(SessionContextTest, InitialEmptyState) {
    const UserId user_id("root");
    const Isbn isbn("ISBN001");

    EXPECT_EQ(session_context_.curr_privilege(), Privilege::GUEST);
    EXPECT_FALSE(session_context_.curr_user_id().has_value());
    EXPECT_FALSE(session_context_.curr_isbn().has_value());
    EXPECT_FALSE(session_context_.is_logged_in(user_id));

    // 空登录栈下的非法操作
    EXPECT_THROW(session_context_.pop_session(), BookStoreError);
    EXPECT_THROW(session_context_.select_book(isbn), BookStoreError);

    // 空登录栈下更新 ISBN 不产生影响
    EXPECT_NO_THROW(session_context_.update_isbn(isbn, Isbn("ISBN002")));

    // 异常操作后仍然保持初始状态
    EXPECT_EQ(session_context_.curr_privilege(), Privilege::GUEST);
    EXPECT_FALSE(session_context_.curr_user_id().has_value());
    EXPECT_FALSE(session_context_.curr_isbn().has_value());
}

// ==================== 登录栈与嵌套登录 ====================

TEST_F(SessionContextTest, PushPopAndNestedSessions) {
    const UserId root("root");
    const UserId alice("alice");
    const UserId bob("bob");

    // 第一层：root
    session_context_.log_in(root, Privilege::ADMIN);

    EXPECT_EQ(session_context_.curr_privilege(), Privilege::ADMIN);
    EXPECT_EQ(session_context_.curr_user_id(), root);
    EXPECT_FALSE(session_context_.curr_isbn().has_value());
    EXPECT_TRUE(session_context_.is_logged_in(root));
    EXPECT_FALSE(session_context_.is_logged_in(alice));

    // 第二层：alice
    session_context_.log_in(alice, Privilege::CUSTOMER);

    EXPECT_EQ(session_context_.curr_privilege(), Privilege::CUSTOMER);
    EXPECT_EQ(session_context_.curr_user_id(), alice);
    EXPECT_TRUE(session_context_.is_logged_in(root));
    EXPECT_TRUE(session_context_.is_logged_in(alice));

    // 第三层：bob
    session_context_.log_in(bob, Privilege::EMPLOYEE);

    EXPECT_EQ(session_context_.curr_privilege(), Privilege::EMPLOYEE);
    EXPECT_EQ(session_context_.curr_user_id(), bob);
    EXPECT_TRUE(session_context_.is_logged_in(root));
    EXPECT_TRUE(session_context_.is_logged_in(alice));
    EXPECT_TRUE(session_context_.is_logged_in(bob));

    // 第四层：重复登录 alice
    session_context_.log_in(alice, Privilege::CUSTOMER);

    EXPECT_EQ(session_context_.curr_user_id(), alice);
    EXPECT_EQ(session_context_.curr_privilege(), Privilege::CUSTOMER);

    // 弹出第四层，恢复 bob
    session_context_.pop_session();

    EXPECT_EQ(session_context_.curr_user_id(), bob);
    EXPECT_EQ(session_context_.curr_privilege(), Privilege::EMPLOYEE);

    // alice 在第二层仍然处于登录状态
    EXPECT_TRUE(session_context_.is_logged_in(alice));

    // 弹出第三层，恢复 alice
    session_context_.pop_session();

    EXPECT_EQ(session_context_.curr_user_id(), alice);
    EXPECT_EQ(session_context_.curr_privilege(), Privilege::CUSTOMER);
    EXPECT_FALSE(session_context_.is_logged_in(bob));

    // 弹出第二层，恢复 root
    session_context_.pop_session();

    EXPECT_EQ(session_context_.curr_user_id(), root);
    EXPECT_EQ(session_context_.curr_privilege(), Privilege::ADMIN);
    EXPECT_FALSE(session_context_.is_logged_in(alice));

    // 弹出第一层，恢复游客状态
    session_context_.pop_session();

    EXPECT_EQ(session_context_.curr_privilege(), Privilege::GUEST);
    EXPECT_FALSE(session_context_.curr_user_id().has_value());
    EXPECT_FALSE(session_context_.curr_isbn().has_value());
    EXPECT_FALSE(session_context_.is_logged_in(root));

    EXPECT_THROW(session_context_.pop_session(), BookStoreError);
}

// ==================== 书籍选择与 ISBN 同步 ====================

TEST_F(SessionContextTest, SelectAndUpdateIsbn) {
    const UserId root("root");
    const UserId alice("alice");
    const UserId bob("bob");
    const UserId charlie("charlie");

    const Isbn isbn_a("ISBN001");
    const Isbn isbn_b("ISBN002");
    const Isbn isbn_c("ISBN003");

    // 第一层：未选择书籍
    session_context_.log_in(root, Privilege::ADMIN);

    EXPECT_FALSE(session_context_.curr_isbn().has_value());

    // 第二层：选择 ISBN001
    session_context_.log_in(alice, Privilege::EMPLOYEE);

    EXPECT_FALSE(session_context_.curr_isbn().has_value());

    session_context_.select_book(isbn_a);

    EXPECT_EQ(session_context_.curr_isbn(), isbn_a);

    // 第三层：新登录帧初始不选中任何书籍，随后选择 ISBN002
    session_context_.log_in(bob, Privilege::EMPLOYEE);

    EXPECT_FALSE(session_context_.curr_isbn().has_value());

    session_context_.select_book(isbn_b);

    EXPECT_EQ(session_context_.curr_isbn(), isbn_b);

    // 第四层：同一账户或新账户再次登录，新帧初始均不选中任何书籍，随后选择 ISBN001
    session_context_.log_in(charlie, Privilege::EMPLOYEE);

    EXPECT_FALSE(session_context_.curr_isbn().has_value());

    session_context_.select_book(isbn_a);

    EXPECT_EQ(session_context_.curr_isbn(), isbn_a);

    // 同一账户重复嵌套登录同样不继承外层选中的书籍
    session_context_.log_in(charlie, Privilege::EMPLOYEE);

    EXPECT_FALSE(session_context_.curr_isbn().has_value());

    session_context_.pop_session();

    EXPECT_EQ(session_context_.curr_isbn(), isbn_a);

    // 将所有登录栈中的 ISBN001 更新为 ISBN003
    session_context_.update_isbn(isbn_a, isbn_c);

    // 第四层应当被更新
    EXPECT_EQ(session_context_.curr_isbn(), isbn_c);

    // 不匹配的 ISBN 不应产生影响
    session_context_.update_isbn(isbn_a, isbn_b);

    EXPECT_EQ(session_context_.curr_isbn(), isbn_c);

    // 第三层选择的是 ISBN002，不受影响
    session_context_.pop_session();

    EXPECT_EQ(session_context_.curr_user_id(), bob);
    EXPECT_EQ(session_context_.curr_isbn(), isbn_b);

    // 第二层原本选择 ISBN001，也应被更新
    session_context_.pop_session();

    EXPECT_EQ(session_context_.curr_user_id(), alice);
    EXPECT_EQ(session_context_.curr_isbn(), isbn_c);

    // 第一层未选择书籍，不受影响
    session_context_.pop_session();

    EXPECT_EQ(session_context_.curr_user_id(), root);
    EXPECT_FALSE(session_context_.curr_isbn().has_value());

    session_context_.pop_session();

    EXPECT_FALSE(session_context_.curr_isbn().has_value());
}

// ==================== 权限检查 ====================

TEST_F(SessionContextTest, RequirePrivilege) {
    // GUEST
    EXPECT_NO_THROW(session_context_.require_privilege(Privilege::GUEST));

    EXPECT_THROW(session_context_.require_privilege(Privilege::CUSTOMER), BookStoreError);
    EXPECT_THROW(session_context_.require_privilege(Privilege::EMPLOYEE), BookStoreError);
    EXPECT_THROW(session_context_.require_privilege(Privilege::ADMIN), BookStoreError);

    // CUSTOMER
    session_context_.log_in(UserId("alice"), Privilege::CUSTOMER);

    EXPECT_NO_THROW(session_context_.require_privilege(Privilege::GUEST));
    EXPECT_NO_THROW(session_context_.require_privilege(Privilege::CUSTOMER));

    EXPECT_THROW(session_context_.require_privilege(Privilege::EMPLOYEE), BookStoreError);
    EXPECT_THROW(session_context_.require_privilege(Privilege::ADMIN), BookStoreError);

    // EMPLOYEE
    session_context_.log_in(UserId("bob"), Privilege::EMPLOYEE);

    EXPECT_NO_THROW(session_context_.require_privilege(Privilege::GUEST));
    EXPECT_NO_THROW(session_context_.require_privilege(Privilege::CUSTOMER));
    EXPECT_NO_THROW(session_context_.require_privilege(Privilege::EMPLOYEE));

    EXPECT_THROW(session_context_.require_privilege(Privilege::ADMIN), BookStoreError);

    // ADMIN
    session_context_.log_in(UserId("root"), Privilege::ADMIN);

    EXPECT_NO_THROW(session_context_.require_privilege(Privilege::GUEST));
    EXPECT_NO_THROW(session_context_.require_privilege(Privilege::CUSTOMER));
    EXPECT_NO_THROW(session_context_.require_privilege(Privilege::EMPLOYEE));
    EXPECT_NO_THROW(session_context_.require_privilege(Privilege::ADMIN));

    // 退出 ADMIN，验证权限恢复
    session_context_.pop_session();

    EXPECT_NO_THROW(session_context_.require_privilege(Privilege::EMPLOYEE));
    EXPECT_THROW(session_context_.require_privilege(Privilege::ADMIN), BookStoreError);

    // 退出 EMPLOYEE
    session_context_.pop_session();

    EXPECT_NO_THROW(session_context_.require_privilege(Privilege::CUSTOMER));
    EXPECT_THROW(session_context_.require_privilege(Privilege::EMPLOYEE), BookStoreError);

    // 恢复 GUEST
    session_context_.pop_session();

    EXPECT_NO_THROW(session_context_.require_privilege(Privilege::GUEST));
    EXPECT_THROW(session_context_.require_privilege(Privilege::CUSTOMER), BookStoreError);
}

// ==================== Session Stack Snapshot ====================

TEST_F(SessionContextTest, SessionStateSnapshot) {
    const UserId root("root");
    const UserId employee("emp1");
    const UserId customer("alice");
    const Isbn isbn_old("ISBN001");
    const Isbn isbn_new("ISBN002");

    // Empty session stack returns an empty snapshot.
    EXPECT_TRUE(session_context_.session_state().empty());

    // Push nested frames and select books independently per frame.
    session_context_.log_in(root, Privilege::ADMIN);
    session_context_.select_book(isbn_old);

    session_context_.log_in(employee, Privilege::EMPLOYEE);
    session_context_.log_in(customer, Privilege::CUSTOMER);

    auto snapshot = session_context_.session_state();
    ASSERT_EQ(snapshot.size(), 3U);

    EXPECT_EQ(snapshot[0].user_id, root);
    EXPECT_EQ(snapshot[0].privilege, Privilege::ADMIN);
    EXPECT_EQ(snapshot[0].isbn, isbn_old);

    EXPECT_EQ(snapshot[1].user_id, employee);
    EXPECT_EQ(snapshot[1].privilege, Privilege::EMPLOYEE);
    EXPECT_FALSE(snapshot[1].isbn.has_value());

    EXPECT_EQ(snapshot[2].user_id, customer);
    EXPECT_EQ(snapshot[2].privilege, Privilege::CUSTOMER);
    EXPECT_FALSE(snapshot[2].isbn.has_value());

    // Mutating the returned copy must not affect internal SessionContext state.
    snapshot.clear();
    EXPECT_EQ(session_context_.session_state().size(), 3U);

    // ISBN synchronization and pop_session must be reflected in subsequent snapshots.
    session_context_.update_isbn(isbn_old, isbn_new);
    session_context_.pop_session();

    const auto after_pop = session_context_.session_state();
    ASSERT_EQ(after_pop.size(), 2U);
    EXPECT_EQ(after_pop[0].user_id, root);
    EXPECT_EQ(after_pop[0].isbn, isbn_new);
    EXPECT_EQ(after_pop[1].user_id, employee);
    EXPECT_FALSE(after_pop[1].isbn.has_value());

    session_context_.pop_session();
    session_context_.pop_session();
    EXPECT_TRUE(session_context_.session_state().empty());
}