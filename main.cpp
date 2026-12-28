
#include "ApplicationGlobal.h"
#include "MainWindow.h"
#include "MyApplication.h"
#include "SelectionOutline.h"
#include "joinpath.h"
#include "ApplicationSettings.h"
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QPluginLoader>
#include <QStandardPaths>
#include <QScreen>
#include "Theme.h"
#include <QStyle>

#ifdef Q_OS_WIN
#include <Windows.h>
#else
#include <dlfcn.h>
#endif

int main(int argc, char *argv[])
{
	putenv("QT_ASSUME_STDERR_HAS_CONSOLE=1");

#ifdef Q_OS_WIN
	putenv("QT_ENABLE_HIGHDPI_SCALING=0");
#endif


#ifdef Q_OS_MACX
	if (1) {
		QApplication a(argc, argv);
		QScreen *screen = QApplication::screens().at(0); // メインスクリーンを取得
		auto ratio = screen->devicePixelRatio();
		char *tmp = (char *)alloca(100);
		sprintf(tmp, "QT_SCALE_FACTOR=%f", 1.0 / ratio);
		putenv(tmp); // いいのかこれで？...
		// ↓たぶん効果無い
		putenv("QT_ENABLE_HIGHDPI_SCALING=0");
		QApplication::setAttribute(Qt::AA_EnableHighDpiScaling, false);
		QApplication::setAttribute(Qt::AA_DisableHighDpiScaling, true);
		QApplication::setAttribute(Qt::AA_DisableHighDpiScaling);
	}
#endif

	ApplicationGlobal g;
	global = &g;

	global->organization_name = "soramimi.jp";
	global->application_name = "Euclase";
	global->generic_config_dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
	global->app_config_dir = global->generic_config_dir / global->organization_name / global->application_name;
	global->config_file_path = joinpath(global->app_config_dir, global->application_name + ".ini");
	if (!QFileInfo(global->app_config_dir).isDir()) {
		QDir().mkpath(global->app_config_dir);
	}

	MyApplication a(argc, argv);

#ifdef USE_CUDA
	using InitCudaPlugin = const CUDAIMAGE_API *(*)(int);
#ifdef Q_OS_WIN
	if (1) {
		QString path = a.applicationDirPath() / "libEuclaseCUDA.dll";
		HMODULE dll = LoadLibraryA(path.toStdString().c_str());
		const auto init_cudaplugin = dll ? reinterpret_cast<InitCudaPlugin>(GetProcAddress(dll, "init_cudaplugin")) : nullptr;
		if (init_cudaplugin) {
			global->cuda = init_cudaplugin(sizeof(CUDAIMAGE_API));
		}
	}
#else
	if (1) {
		auto toStdString = [](QString const &s){
			QByteArray ba = s.toUtf8();
			return std::string(ba.data(), ba.size());
		};
		QString path = a.applicationDirPath() / "libEuclaseCUDA.so";
		void *so = dlopen(toStdString(path).c_str(), RTLD_NOW);
		const auto init_cudaplugin = so ? reinterpret_cast<InitCudaPlugin>(dlsym(so, "init_cudaplugin")) : nullptr;
		if (init_cudaplugin) {
			global->cuda = init_cudaplugin(sizeof(CUDAIMAGE_API));
		}
	}
#endif
	if (global->cuda) {
		void (**fns)() = (void (**)())global->cuda;
		for (int i = 0; i < sizeof(CUDAIMAGE_API) / sizeof(void (*)()); i++) {
			if (!fns[i]) {
				global->cuda = nullptr;
				break;
			}
		}
	}
	if (!global->cuda) {
		qDebug() << "Could not use CUDA.";
	}
#endif

	if (1) {
		QPluginLoader loader("darkstyleplugin");
		
		bool darkstyle = true;
		if (darkstyle) {
			auto theme = createDarkTheme();
			a.setStyle(theme->newStyle());
			a.setPalette(a.style()->standardPalette());
		} else {
			auto theme = createLightTheme();
			a.setStyle(theme->newStyle());
#ifndef Q_OS_WIN
			a.setPalette(a.style()->standardPalette());
#endif
		}
	}	

	qRegisterMetaType<SelectionOutline>("SelectionOutline");
	qRegisterMetaType<MainTool>("MainTool");

	MainWindow w;
	w.setWindowIcon(QIcon(":/image/icon.png"));
	w.show();

	return a.exec();
}

