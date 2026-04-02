/*
 * Callback System Tests
 */

#include "../TestHarness.h"
#include "UmfeldCallbacks.h"

namespace {
    int setup_called = 0;
    int draw_called = 0;
    int update_called = 0;
    int shutdown_called = 0;

    void reset_counts() {
        setup_called = 0;
        draw_called = 0;
        update_called = 0;
        shutdown_called = 0;
    }

    void test_setup() { setup_called++; }
    void test_draw() { draw_called++; }
    void test_update() { update_called++; }
    void test_shutdown() { shutdown_called++; }
}

TEST(Callbacks, Registration) {
    reset_counts();
    umfeld::set_setup_callback(test_setup);
    umfeld::set_draw_callback(test_draw);
    umfeld::set_update_callback(test_update);
    umfeld::set_shutdown_callback(test_shutdown);
    
    umfeld::run_setup_callback();
    umfeld::run_draw_callback();
    umfeld::run_update_callback();
    umfeld::run_shutdown_callback();
    
    CHECK_EQ(setup_called, 1);
    CHECK_EQ(draw_called, 1);
    CHECK_EQ(update_called, 1);
    CHECK_EQ(shutdown_called, 1);
}

TEST(Callbacks, MultipleCalls) {
    reset_counts();
    umfeld::set_draw_callback(test_draw);
    
    umfeld::run_draw_callback();
    umfeld::run_draw_callback();
    umfeld::run_draw_callback();
    
    CHECK_EQ(draw_called, 3);
}
