// main.cpp
// Vorerst NUR UCI-Modus -- kein GUI-Zweig, keine Pipe-Erkennung. Das war der
// main.cpp-Trick fuer spaeter (GUI per Doppelklick, UCI wenn von einer
// Schach-GUI/cutechess gestartet) -- kommt zurueck, sobald gui.cpp dran ist.
//
// Ganz normales Konsolenprogramm (main() statt wWinMain()) -- deshalb auch
// KEIN -mwindows/-municode mehr in der CMakeLists.txt noetig, siehe dort.
int run_uci();

int main() {
    return run_uci();
}
