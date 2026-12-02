#include <test.h>

#include <item_lib.h>
#include <cf3.defs.h>
#include <processes_select.c>

static void test_SplitProcLine_windows(void)
{

    char buf[CF_BUFSIZE];
    snprintf(buf, sizeof(buf), "%-20s %5s %s %s %8s %8s %-3s %s %s %5s %s",
             "USER", "PID", "%CPU", "%MEM", "VSZ", "RSS", "TTY", "STAT", "START", "TIME", "COMMAND");

    char *names[CF_PROCCOLS] = {0};
    int start[CF_PROCCOLS];
    int end[CF_PROCCOLS];

    GetProcessColumnNames(buf, names, start, end);

    const char *const proc_line = "NETWORK SERVICE        540  0.0  0.3     5092     11180 ?   ?    Apr28 00:00 C:\\Windows\\system32\\svchost.exe -k RPCSS -p";
    time_t pstime = time(NULL);

    char *column[CF_PROCCOLS] = {0};

    bool ret = SplitProcLine(proc_line, pstime, names, start, end, PCA_AllColumnsPresent, column);
    assert_true(ret);
    assert_string_equal(column[0], "NETWORK SERVICE");

    for (int i = 0; i < CF_PROCCOLS; i++)
    {
        free(names[i]);
        free(column[i]);
    }
}

#ifndef _WIN32
static void create_exec_ps_stub(const char *path)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0755);
    assert_true(fd >= 0);
    assert_true(write(fd, "#!/bin/sh\n", 10) == 10);
    close(fd);
    assert_int_equal(chmod(path, 0755), 0);
}

static void test_resolve_termux_ps_command(void)
{
    char tmpl[] = "/tmp/cf_termux_ps_XXXXXX";
    const char *root = mkdtemp(tmpl);
    assert_true(root != NULL);

    char bindir[CF_BUFSIZE];
    char bindir_ps[CF_BUFSIZE];
    char env_prefix[CF_BUFSIZE];
    char env_bin[CF_BUFSIZE];
    char env_ps[CF_BUFSIZE];
    char default_ps[CF_BUFSIZE];
    char buf[CF_BUFSIZE];

    xsnprintf(bindir, sizeof(bindir), "%s/bindir", root);
    xsnprintf(bindir_ps, sizeof(bindir_ps), "%s/ps", bindir);
    xsnprintf(env_prefix, sizeof(env_prefix), "%s/prefix", root);
    xsnprintf(env_bin, sizeof(env_bin), "%s/bin", env_prefix);
    xsnprintf(env_ps, sizeof(env_ps), "%s/ps", env_bin);
    xsnprintf(default_ps, sizeof(default_ps), "%s/default_ps", root);

    assert_int_equal(mkdir(bindir, 0755), 0);
    assert_int_equal(mkdir(env_prefix, 0755), 0);
    assert_int_equal(mkdir(env_bin, 0755), 0);

    create_exec_ps_stub(bindir_ps);
    create_exec_ps_stub(env_ps);
    create_exec_ps_stub(default_ps);

    /* 1. Compile-time bindir takes precedence over env_prefix even as root */
    const char *res = ResolveTermuxPsCommand(bindir, env_prefix, 0, default_ps,
                                             buf, sizeof(buf));
    assert_string_equal(res, bindir_ps);

    /* 2. Remove bindir/ps; non-root accepts valid env_prefix/bin/ps */
    unlink(bindir_ps);
    res = ResolveTermuxPsCommand(bindir, env_prefix, 1000, default_ps,
                                 buf, sizeof(buf));
    if (access("/data/data/com.termux/files/usr/bin/ps", X_OK) != 0)
    {
        assert_string_equal(res, env_ps);
    }

    /* 3. Root ignores untrusted env_prefix; traversal/spaces rejected too */
    res = ResolveTermuxPsCommand(NULL, env_prefix, 0, default_ps,
                                 buf, sizeof(buf));
    assert_string_not_equal(res, env_ps);

    char trav_prefix[CF_BUFSIZE];
    xsnprintf(trav_prefix, sizeof(trav_prefix), "%s/../prefix", root);
    res = ResolveTermuxPsCommand(NULL, trav_prefix, 1000, default_ps,
                                 buf, sizeof(buf));
    assert_string_not_equal(res, env_ps);

    res = ResolveTermuxPsCommand(NULL, "relative/prefix", 1000, default_ps,
                                 buf, sizeof(buf));
    assert_string_not_equal(res, env_ps);

    unlink(default_ps);
    unlink(env_ps);
    rmdir(env_bin);
    rmdir(env_prefix);
    rmdir(bindir);
    rmdir(root);
}
#endif /* !_WIN32 */

int main()
{
    PRINT_TEST_BANNER();
    const UnitTest tests[] =
    {
          unit_test(test_SplitProcLine_windows),
#ifndef _WIN32
          unit_test(test_resolve_termux_ps_command),
#endif
    };

    return run_tests(tests);
}
