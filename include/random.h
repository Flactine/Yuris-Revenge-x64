// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
class NoInitClass;
#endif

class RandomClass {
	public:
		RandomClass(unsigned seed=0);

		operator int(void) {return(operator()());};
		int operator() (void);
		int operator() (int minval, int maxval);

		enum {
			SIGNIFICANT_BITS=15
		};

	protected:
		unsigned int Seed;

		enum {
			MULT_CONSTANT=0x41C64E6D,
			ADD_CONSTANT=0x00003039,
			THROW_AWAY_BITS=10
		};
};

class Random2Class {
	public:
		Random2Class(unsigned seed=0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// The scenario image already contains both cursors and the table.
		explicit Random2Class(const NoInitClass &) noexcept {}
		bool Valid_State() const noexcept {
			return unsigned(Index1) < TABLE_SIZE && unsigned(Index2) < TABLE_SIZE;
		}
		unsigned long long Diagnostic_State_Hash(void) const;
		bool Restore_Replay_State(int first, int second, const int (&values)[250]) noexcept
		{
			if (unsigned(first) >= TABLE_SIZE || unsigned(second) >= TABLE_SIZE) return false;
			Index1 = first;
			Index2 = second;
			for (int i = 0; i < TABLE_SIZE; ++i) Table[i] = values[i];
			return true;
		}
		void Copy_Replay_State(int &first, int &second, int (&values)[250]) const noexcept
		{
			first = Index1;
			second = Index2;
			for (int i = 0; i < TABLE_SIZE; ++i) values[i] = Table[i];
		}
#endif

		operator int(void) {return(operator()());};
		int operator() (void);
		int operator() (int minval, int maxval);

		enum {
			TABLE_SIZE = 250,
			SIGNIFICANT_BITS=32
		};

		// While set, the generator yields zero without advancing its table.
		bool unknown_00;

	protected:
		int Index1;
		int Index2;
		int Table[TABLE_SIZE];
};

class Random3Class {
	public:
		Random3Class(unsigned seed1=0, unsigned seed2=0);

		operator int(void) {return(operator()());};
		int operator() (void);
		int operator() (int minval, int maxval);

		enum {
			TABLE_SIZE = 20,
			SIGNIFICANT_BITS=32
		};

	protected:
		static int Mix1[TABLE_SIZE];
		static int Mix2[TABLE_SIZE];
		int Seed;
		int Index;
};

template<class T>
int Pick_Random_Number(T & generator, int minval, int maxval)
{

	if (minval == maxval) return(minval);

	if (minval > maxval) {
		int temp = minval;
		minval = maxval;
		maxval = temp;
	}

	int magnitude = maxval - minval;
	int highbit = T::SIGNIFICANT_BITS-1;
	while ((magnitude & (1 << highbit)) == 0 && highbit > 0) {
		highbit--;
	}

	int mask = ~( (~0L) << (highbit+1));

	int pick = magnitude+1;
	while (pick > magnitude) {
		pick = generator() & mask;
	}

	return(pick + minval);
}
