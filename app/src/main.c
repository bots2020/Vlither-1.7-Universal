#include "game/game.h"
#include "resource_paths.h"
#include "launcher_ipc.h"

int main(int argc, char** argv) {
	vlither_log_init();
	vl_launcher_initialize(argc, argv);
	if (!vlither_paths_init()) return 1;
	int result = create_game(argc, argv);
	vl_launcher_close();
	return result;
}
