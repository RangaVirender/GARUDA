#pragma once
#include <string>
#include <fstream>
#include <cerrno>
#include <fcntl.h>   // open
#include <unistd.h>  // read, close
#include "class_declarations.h"

// Drains everything readable on fd right now and returns it, leaving fd
// positioned ready for the next call. Caller keeps ownership of fd.
//
// Deliberately POSIX read() rather than an ifstream/istreambuf_iterator: the
// log file is being appended to by ./sim while we read it, and on a WSL drvfs
// mount (the /mnt/d/... this lives on) a read of a file another process is
// writing can intermittently fail with ENODATA ("No data available").
// libstdc++'s basic_filebuf::underflow turns any such failure into a thrown
// std::ios_base::failure REGARDLESS of the stream's exception mask - so a
// plain, unchecked ifstream read is enough to throw - and nothing in the ROOT
// event loop catches it, so the whole GUI dies with "terminate called after
// throwing an instance of 'std::__ios_failure'". The backgrounded ./sim is a
// separate process, so it carries on to the end regardless, which is why the
// log file kept growing after the window vanished.
//
// Here a failed read is simply "nothing new to show this time round". A read
// that fails leaves the file offset untouched, so those bytes are picked up by
// the next call - which is also why nothing has to track a byte position:
// keeping one fd open across the whole run makes the kernel's own file offset
// the bookmark.
static string read_open_fd(int fd)
{
   string out;
   if (fd < 0) return out;

   char buf[65536];
   for (;;)
   {
       ssize_t n = ::read(fd, buf, sizeof(buf));
       if (n < 0 && errno == EINTR) continue; // a signal, not a real failure
       if (n <= 0) break;                     // 0 = caught up with the writer, <0 = give up for now
       out.append(buf, (size_t)n);
   }
   return out;
}

// One-shot whole-file read, for the small files that are only read once the
// run is over (pid, exit status, and the finished log).
static string read_whole_file(const char *path)
{
   int fd = ::open(path, O_RDONLY);
   if (fd < 0) return string();

   string out = read_open_fd(fd);
   ::close(fd);
   return out;
}

// A run and a stop are never both available, so one button serves as both.
// sim_running covers a standalone run as well as each step of a batch, so
// the button reads "Stop Simulation" either way; batch_running additionally
// switches it to "Stop Batch" since stopping there also halts the sweep.
//
// While idle the button also says whether clicking it will start a batch, so
// that isn't something the user has to infer from the tick boxes. Both kinds
// count: the Batch mode sweep, and a selection batch (two or more isotopes
// and/or materials ticked, which runs one simulation per combination without
// the Batch mode box being on at all - see run_sim_button_clicked()). The
// isotope count only makes a batch while the Radioactive nuclei source is
// selected, the same rule update_info_frame() uses.
void MyMainFrame::update_run_sim_button_mode()
{
   // Called from update_batch_ui_state(), which the constructor already runs
   // once before this button exists.
   if (!run_sim_button) return;

   bool batch_pending = (batch_mode_checkbox->GetState() == kButtonDown)
                     || (rad_source_rbtn[0]->IsOn() && selected_isotope_count() > 1)
                     || (selected_material_count() > 1);

   run_sim_button->SetText(!sim_running
                           ? (batch_pending ? "Run Simulation (Batch mode)" : "Run Simulation")
                           : (batch_running ? "Stop Batch" : "Stop Simulation"));
   run_sim_button->SetTextColor(sim_running ? kRed : kBlue); // kBlue is what set_style() gives buttons
   run_sim_button->Layout();
}

// sim_pid is the actual "./sim" process's own pid (see launch_and_wait_for_sim() -
// the wrapper subshell execs into it directly, so there's no intermediate
// shell layer to worry about), captured once at launch. A plain liveness
// check on it (`kill -0`) tells us whether this run has finished, without
// matching "sim" by name.
bool MyMainFrame::is_sim_process_running()
{
   if (sim_pid <= 0) return false;
   return gSystem->Exec(TString::Format("kill -0 %d > /dev/null 2>&1", sim_pid)) == 0;
}

// Sends SIGTERM, gives the process a moment to exit cleanly (Geant4 unwinds
// its run manager/threads on the way out), then SIGKILL if it is still
// around. The status-file poll loop in launch_and_wait_for_sim() notices the
// process has finished and unblocks on its own once it's gone.
void MyMainFrame::stop_running_sim()
{
   sim_stop_requested = true;

   // sim_pid is normally set by launch_and_wait_for_sim()'s own pid-
   // acquisition loop well before a user could click Stop - but that loop
   // gives up after ~1 s, and on a slow/contended machine the pid file can
   // still not exist yet at that point, leaving sim_pid at 0 for the rest of
   // the run. Without this, is_sim_process_running() below returns false
   // unconditionally (sim_pid <= 0 short-circuits it) and Stop becomes a
   // silent no-op even though the simulation is very much still running.
   // Retry the same read here, since by the time Stop is clicked the file
   // has almost certainly appeared by now.
   if (sim_pid <= 0 && sim_running)
   {
       TString sim_pid_path = "sim_run_pid.txt";
       gSystem->PrependPathName(gSystem->pwd(), sim_pid_path);
       for (int i = 0; i < 20 && sim_pid <= 0; ++i)
       {
           string pid_text = read_whole_file(sim_pid_path.Data());
           if (!pid_text.empty()) sim_pid = atoi(pid_text.c_str());
           if (sim_pid <= 0) gSystem->Sleep(50);
       }
       if (sim_pid <= 0)
       {
           cout << "\033[31m" << "ERROR: Could not determine the simulation's process id - "
                << "Stop cannot signal it. It will keep running; kill it manually if needed."
                << "\033[0m" << endl;
           return;
       }
   }

   if (!is_sim_process_running()) return;

   cout << "\033[33m" << "Stopping simulation..." << "\033[0m" << endl;
   gSystem->Exec(TString::Format("kill -TERM %d", sim_pid));

   for (int i = 0; i < 25 && is_sim_process_running(); ++i) // up to ~2.5 s
       gSystem->Sleep(100);

   if (is_sim_process_running())
   {
       cout << "\033[33m" << "Simulation still running, sending SIGKILL..." << "\033[0m" << endl;
       gSystem->Exec(TString::Format("kill -KILL %d", sim_pid));
   }
}

// Runs exe_command in the background, polls until it finishes (or the user
// hits Stop), and reports whether it succeeded - re-enabling the GUI on
// every exit path.
bool MyMainFrame::launch_and_wait_for_sim(const TString &exe_command)
{
   cout << "\033[33m" << "Command to be executed: " << exe_command << "\033[0m" << endl;

   // Run the simulation in the background instead of letting Exec() block,
   // so the GUI event loop keeps running and the Stop button (run_sim_button
   // while sim_running - see stop_running_sim()) can actually be clicked
   // while the run is in progress.
   //
   // Log/status/pid paths must be ABSOLUTE. exe_command starts with
   // "cd src/build", so it runs from there - relative paths here would be
   // written there while the ifstreams below read them relative to GARUDA's
   // own directory, leaving them permanently unreadable. Keeping them
   // outside src/build also stops "Clear build folder" deleting them.
   TString sim_log_path = "sim_run_log.txt";
   gSystem->PrependPathName(gSystem->pwd(), sim_log_path);
   TString sim_status_path = "sim_run_status.txt";
   gSystem->PrependPathName(gSystem->pwd(), sim_status_path);
   TString sim_pid_path = "sim_run_pid.txt";
   gSystem->PrependPathName(gSystem->pwd(), sim_pid_path);

   // Remove any previous log/status/pid first: if the simulation dies before
   // the log is created, or before it finishes, a stale file would be read
   // as though it described this run - the status file in particular is
   // also the poll loop's only "the run is done" signal.
   gSystem->Unlink(sim_log_path.Data());
   gSystem->Unlink(sim_status_path.Data());
   gSystem->Unlink(sim_pid_path.Data());

   // "(cd src/build && exec ./sim ...)" runs as its own subshell (the
   // parens), and the leading "exec" makes that subshell replace itself with
   // the sim process rather than staying around as an extra bash layer - so
   // the "echo \$!" right after backgrounding it captures sim's own pid, not
   // a wrapper's. (Without "exec" a "cmd1 && cmd2" list, once backgrounded,
   // keeps the subshell alive as cmd2's parent; killing just that subshell's
   // pid would then leave cmd2 running, orphaned - confirmed experimentally
   // while building this.) The pid is used by is_sim_process_running() and
   // stop_running_sim() to target this run directly instead of matching
   // "sim" by name.
   //
   // The whole thing is wrapped in one more "bash -c '...'" (backgrounded by
   // the outer shell gSystem->Exec() runs this through) so that outer shell
   // returns immediately while the inner bash sticks around to redirect
   // output to the log file, capture the pid, and - via "wait \$!" - block
   // until sim exits and record its real exit status. "\$!"/"\$?" (escaped)
   // are deliberate: unescaped, the OUTER shell would expand them itself
   // (using its own, unrelated state) while building bash's argument string,
   // before bash ever sees them - confirmed experimentally, and it's also
   // why bare "wait" (no argument) can't be used here: with no argument it
   // always returns 0, regardless of what it waited for.
   TString exe_command_execd = exe_command;
   exe_command_execd.ReplaceAll("&& ./sim ", "&& exec ./sim ");
   TString exec_command = TString("bash -c \"(") + exe_command_execd + ") > '" + sim_log_path
                         + "' 2>&1 & echo \\$! > '" + sim_pid_path
                         + "'; wait \\$!; echo \\$? > '" + sim_status_path + "'\" &";

   gSystem->Exec(exec_command); // returns almost immediately; see comment above

   sim_pid = 0;
   for (int i = 0; i < 20 && sim_pid <= 0; ++i) // pid file appears within a few ms; give it up to ~1 s
   {
       string pid_text = read_whole_file(sim_pid_path.Data());
       if (!pid_text.empty()) sim_pid = atoi(pid_text.c_str());
       if (sim_pid <= 0) gSystem->Sleep(50);
   }

   sim_running = true;
   sim_stop_requested = false;
   update_run_sim_button_mode(); // run_sim_button becomes the Stop button
   gClient->ProcessEventsFor(this);

   // Poll for the status file rather than the process itself: it only
   // appears once sim has actually finished, whether that's a normal exit or
   // stop_running_sim() killing it, so one wait loop covers both. Keep
   // pumping the GUI event loop so Stop clicks (and the "Working..." label)
   // are actually delivered/painted meanwhile.
   //
   // Each poll echoes only what ./sim has appended since the last one -
   // otherwise its progress output (Geant4 run messages, warnings, etc.) sits
   // invisible in the log file until the run ends, since the whole thing runs
   // backgrounded/redirected (see exec_command above).
   //
   // The log is opened ONCE and the same fd is held for the whole run, so a
   // poll costs a single read() and nothing else - no repeated open/seek/close
   // of a file on the drvfs mount, and no byte position to track, since the
   // fd's own offset is the bookmark. The open is retried each poll until it
   // succeeds because the file only appears once the backgrounded shell gets
   // round to creating it.
   int sim_log_fd = -1;
   auto print_new_sim_log_output = [&]()
   {
       if (sim_log_fd < 0) sim_log_fd = ::open(sim_log_path.Data(), O_RDONLY);

       string new_output = read_open_fd(sim_log_fd);
       if (!new_output.empty()) cout << new_output << std::flush;
   };

   // Two different rates on purpose. The event loop still gets pumped every
   // 150 ms, since that interval is what Stop-click latency and label
   // repainting are bound by, while the log is drained once a second. Note
   // that ./sim's stdout is a file rather than a tty, so libc block-buffers it
   // and the output arrives in ~4 KB bursts regardless - polling faster than
   // this would not make it any more live.
   const int poll_ms = 150;
   const int log_read_every = 1000 / poll_ms; // drain the log once per second
   for (int tick = 0; gSystem->AccessPathName(sim_status_path.Data()); ++tick)
   {
       gSystem->Sleep(poll_ms);
       gClient->ProcessEventsFor(this);
       if (tick % log_read_every == 0) print_new_sim_log_output();
   }
   print_new_sim_log_output(); // catch whatever was written right before the status file appeared

   if (sim_log_fd >= 0) ::close(sim_log_fd);

   bool stopped_by_user = sim_stop_requested;
   sim_running = false;
   sim_stop_requested = false;
   update_run_sim_button_mode();

   int sim_status = 1; // treat an unreadable status file as failure
   string status_text = read_whole_file(sim_status_path.Data());
   if (!status_text.empty()) sim_status = atoi(status_text.c_str());

   string sim_output_cpp = read_whole_file(sim_log_path.Data());
   if (sim_output_cpp.empty())
       cout << "\033[33m" << "Warning: could not read " << sim_log_path << "\033[0m" << endl;

   if (stopped_by_user)
   {
       cout << "\033[33m" << "Simulation stopped by user." << "\033[0m" << endl;
       status_label->SetText("");
       MyMainFrame::enable_everything();
       return false;
   }

   if (sim_status != 0)
    {
       cout << "\033[31m" << "ERROR: Simulation failed..." << "\033[0m" << endl;

        string search_string = "error while loading shared libraries:";

       if (sim_output_cpp.find(search_string) != string::npos)
         {
             cout << "\033[31m" << "ERROR: couldnt find GEANT4... Source geant4.sh file..." << "\033[0m" << endl;
             status_label->SetText("ERROR!");
             MyMainFrame::enable_everything();
             return false;
         }
       status_label->SetText("");
       MyMainFrame::enable_everything();
       return false;
    }
    else
    {
       cout << "\033[33m" << "Simulation ran successfully..." << "\033[0m" << endl;
    }
    status_label->SetText("");
   MyMainFrame::enable_everything();
   return true;
}
