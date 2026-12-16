#include "stdafx.h"
#include "gfx/GfxTrace.h"
#include "SkillManager.h"
#include "ZzzOpenglUtil.h"
#include "steady_clock.h"
#include "wsclientinline.h"
#include "Time/Timer.h"

csteady_clock::csteady_clock()
{
	ping_reg_id = 0;
	counterframe = 0;
	deltaAccumulated = 0.0;
	fpsNormalizer = REFERENCE_FPS;

	speedNormalizer = 1.0;
	normal_check = true;

	frame_limit = 1.f;
	//mainthread = GetTickCount64();

	mainthread = std::chrono::high_resolution_clock::now();
	last_check_time = std::chrono::high_resolution_clock::now();

	threadTime = new CTimer();
}

csteady_clock::~csteady_clock()
{
	SAFE_DELETE(threadTime);
}

bool csteady_clock::CheckNormalizer()
{
	return normal_check;
}

double csteady_clock::GetNormalizerFps()
{
	return speedNormalizer;
}

double csteady_clock::GetDeltAccumulated()
{
	return deltaAccumulated;
}

int csteady_clock::GetLimitFps()
{
	// FpsRenderMax (MainInfo.ini -> av-code45.pak) e usado literalmente:
	//   1  -> limite de 1 FPS
	//   12 -> limite de 12 FPS
	//   24 -> limite de 24 FPS
	// Valores fora da faixa valida caem no padrao de 60 FPS.
	int fps = gmProtect->ajust_fps_render;
	if (fps < 1)
		return 60;
	if (fps > 240)
		return 240;
	return fps;
}

int csteady_clock::Getframe_per_second()
{
	return 1000 / this->GetLimitFps();
}

void csteady_clock::ResetAfterResume()
{
	// Descarta o intervalo de suspensao: sem isso o primeiro frame apos o
	// resume tem um delta de minutos e faz cooldowns/animacoes saltarem.
	const auto now = std::chrono::high_resolution_clock::now();
	mainthread = now;
	last_check_time = now;
	save_time = threadTime->GetTimeElapsed();
	counterframe = 0;
	normal_check = true;
	frame_limit.intervalSet(1.0f);
}

void csteady_clock::normalizefps()
{
	if (this->GetLimitFps() == (int)REFERENCE_FPS)
	{
		normal_check = true;
		return;
	}

	auto current_time = std::chrono::high_resolution_clock::now();

	double elapsed_time = std::chrono::duration<double>(current_time - last_check_time).count();

	double normalize_interval = 1.0 / REFERENCE_FPS;

	if (elapsed_time >= normalize_interval)
	{
		normal_check = true;
		last_check_time = current_time;
	}
	else
	{
		normal_check = false;
	}
}

void csteady_clock::LoadInformationFps()
{
	static bool timeinit = false;

	if (!timeinit)
	{
		timeinit = true;
		counterframe = 0;
		frame_limit = 1.0;
		FPS = this->GetLimitFps();
		mainthread = std::chrono::high_resolution_clock::now();
		save_time = threadTime->GetTimeElapsed();
	}

	WorldTime = static_cast<float>(timeGetTime());

	auto current_time = threadTime->GetTimeElapsed();
	double difTime = (current_time - save_time);

	// Apos repouso/parada longa o delta pode ser de minutos, o que fazia
	// cooldowns e animacoes darem um salto. Em condicoes normais o frame
	// leva 8-40ms e nada muda.
	if (difTime > 100.0)
	{
		difTime = 100.0;
	}

	DeltaT = (difTime <= 0.0) ? 0.01 : (difTime * 0.001); // it just cant be 0
	fpsNormalizer = std::ceil((1.0 / DeltaT));

	speedNormalizer = (double)min((REFERENCE_FPS / fpsNormalizer), 1.0);
	save_time = current_time;
	counterframe++;

	bool finishwating = frame_limit.hasElapsed();
	//
	if (finishwating)
	{
		FPS = counterframe > this->GetLimitFps() ? this->GetLimitFps() : counterframe;
		counterframe = 0;
	}

	if (SceneFlag == MAIN_SCENE)
	{
		if (finishwating)
		{
			runtime_send_ping();
		}
		gSkillManager.CalcSkillDelay(static_cast<int>(difTime));
	}

	deltaAccumulated += speedNormalizer;

	normalizefps();
}

std::chrono::steady_clock::time_point csteady_clock::GetthreadTime()
{
	auto thread_tick = mainthread;
	mainthread = std::chrono::high_resolution_clock::now();
	return thread_tick;
	//uintmax_t thread_tick = mainthread;
	//mainthread = GetTickCount64();

	//return thread_tick;
}

uintmax_t csteady_clock::thread_sleep(const std::chrono::steady_clock::time_point thread_tick)
{
	const double frameavg = 1.0 / (double)this->GetLimitFps();

	// Medir o frame COMPLETO (render incluido). Antes era usado 'mainthread',
	// que era marcado no inicio do render: o tempo de desenho ficava de fora
	// e o cliente dormia quase um frame inteiro depois de renderizar, o que
	// derrubava o FPS em processadores lentos/de 2 nucleos.
	const auto now = std::chrono::high_resolution_clock::now();
	double frame_time = std::chrono::duration<double>(now - thread_tick).count();

	const double workMs = frame_time * 1000.0;
	m_LastWorkMs = workMs;

	// PASSO 1 (medicao): tempo de TRABALHO antes da espera. Se ele se
	// aproxima do orcamento do limite de FPS, o gargalo e CPU/GPU; se ficar bem abaixo,
	// ha folga e vale testar um limite maior. Ativo apenas com --gfx-verbose
	// ou Verbose=1 (Trace() nao faz nada quando desligado).
	if (gfx::TraceIsEnabled())
	{
		static double sumWorkMs = 0.0;
		static double maxWorkMs = 0.0;
		static unsigned samples = 0;
		static unsigned overBudget = 0;

		const double budgetMs = frameavg * 1000.0;
		sumWorkMs += workMs;
		if (workMs > maxWorkMs)
			maxWorkMs = workMs;
		if (workMs >= budgetMs)
			++overBudget;

		if (++samples >= 120)
		{
			gfx::Trace("[gfx-perf] limite=%d fps_alvo=%.1f trabalho_medio=%.2fms max=%.2fms orcamento=%.2fms estourou=%u/%u",
				this->GetLimitFps(), 1000.0 / budgetMs,
				sumWorkMs / samples, maxWorkMs, budgetMs, overBudget, samples);
			sumWorkMs = 0.0;
			maxWorkMs = 0.0;
			samples = 0;
			overBudget = 0;
		}
	}

	if (frame_time < frameavg)
	{
		const auto deadline = thread_tick + std::chrono::microseconds(
			static_cast<int64_t>(frameavg * 1000000.0));

		// Espera ate o prazo do proximo frame, mas acorda para despachar
		// mensagens do Windows. Mantem o FPS exato e o input responsivo.
		bool bQuit = false;
		while (!bQuit)
		{
			const auto current = std::chrono::high_resolution_clock::now();
			if (current >= deadline)
			{
				break;
			}

			const auto remainingUs = std::chrono::duration_cast<std::chrono::microseconds>(
				deadline - current).count();
			DWORD waitMs = static_cast<DWORD>((remainingUs + 999) / 1000);
			if (waitMs == 0)
			{
				waitMs = 1;
			}

			const DWORD ret = ::MsgWaitForMultipleObjects(0, NULL, FALSE, waitMs, QS_ALLINPUT);
			if (ret == WAIT_OBJECT_0)
			{
				MSG msg;
				while (::PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
				{
					if (msg.message == WM_QUIT)
					{
						::PostQuitMessage(static_cast<int>(msg.wParam));
						bQuit = true;
						break;
					}
					::TranslateMessage(&msg);
					::DispatchMessage(&msg);
				}
			}
			else if (ret == WAIT_TIMEOUT)
			{
				break;
			}
		}

		mainthread = std::chrono::high_resolution_clock::now();
		frame_time = std::chrono::duration<double>(mainthread - thread_tick).count();
	}
	else
	{
		mainthread = now;
	}

	return static_cast<uintmax_t>(frame_time * 1000);
}

bool csteady_clock::rand_calc_check(int fr)
{
	static std::random_device rd;  // a seed source for the random number engine
	static std::mt19937 gen(rd()); // mersenne_twister_engine seeded with rd()
	static std::uniform_real_distribution<> distrib(0.0, 1.0);

	const auto rand_value = distrib(gen);
	const auto chance = (fr == 1) ? speedNormalizer : (1.0 / fr) * speedNormalizer;

	return rand_value <= chance;
}

void csteady_clock::runtime_send_ping()
{
	int ping_id = ping_reg_id++;

	SendPing(ping_id);

	pingMap[ping_id] = std::chrono::high_resolution_clock::now();
}

void csteady_clock::runtime_recv_ping(int ping_id)
{
	if (pingMap.find(ping_id) != pingMap.end())
	{
		auto endTime = std::chrono::high_resolution_clock::now();
		auto startTime = pingMap[ping_id];
		pingMap.erase(ping_id);
		ping_time = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime).count();
	}
}

int csteady_clock::get_ping_time()
{
	return ping_time;
}

csteady_clock* csteady_clock::Instance()
{
	static csteady_clock sInstance;
	return &sInstance;
}

DWORD standlimit(DWORD x)
{
	if (gsteady_clock->GetLimitFps() == (int)REFERENCE_FPS)
		return x;

	return (gsteady_clock->GetLimitFps() / REFERENCE_FPS * x);
}

double timepow(double x)
{
	if (gsteady_clock->GetLimitFps() == (int)REFERENCE_FPS)
		return x;

	//return pow(x, gsteady_clock->GetNormalizerFps());
	return pow(x, DeltaT * REFERENCE_FPS);
}

double timefac(double x)
{
	if (gsteady_clock->GetLimitFps() == (int)REFERENCE_FPS)
		return x;

	//return (x * gsteady_clock->GetNormalizerFps());
	return (x * DeltaT * REFERENCE_FPS);
}

double timeNormalizer(double x)
{
	if (gsteady_clock->GetLimitFps() == (int)REFERENCE_FPS)
		return x;

	return (x * gsteady_clock->GetNormalizerFps());
}

bool steady_clock_::numeral(int element) const
{
	if (_runvalueback >= _runvalue)
		return (_runvalueback >= element && _runvalue <= element);
	else
		return (_runvalue >= element && _runvalueback <= element);
}

bool steady_clock_::duration(int element)
{
	if (_runvalueback >= _runvalue)
	{
		return _runvalue <= (std::floor((_runvalueback / element)) * element);
	}
	else
	{
		return _runvalue >= (std::ceil((_runvalueback / element)) * element);
	}
}

bool steady_clock_::residual_duration(int element, int time)
{
	int multiplo;
	double residual_memory1, residual_memory2;

	if (_runvalueback >= _runvalue)
	{
		multiplo = (std::floor((_runvalueback / element)) * element);

		residual_memory1 = (_runvalue - multiplo);
		residual_memory2 = (_runvalueback - multiplo);

		return (residual_memory2 >= time && residual_memory1 <= time);
	}
	else
	{
		multiplo = (std::floor((_runvalue / element)) * element);

		residual_memory1 = (_runvalue - multiplo);
		residual_memory2 = (_runvalueback - multiplo);

		return (residual_memory2 <= time && residual_memory1 >= time);
	}
}

int steady_clock_::factor_res(int time)
{
	int rounded_back = 0;
	int rounded_value = 0;

	if (_runvalueback >= _runvalue)
	{
		rounded_back = static_cast<int>(std::floor(_runvalueback));
		rounded_value = static_cast<int>(std::ceil(_runvalue));
	}
	else
	{
		rounded_back = static_cast<int>(std::ceil(_runvalueback));
		rounded_value = static_cast<int>(std::floor(_runvalue));
	}

	if (rounded_back == rounded_value)
	{
		return (rounded_value % time);
	}
	return -1;
}
