#include <Numerics/Vectors.h>

namespace Kernel::Numerics
{
	template<typename Type>
		requires NumberBase<Type>
	Vect2D<Type>::operator Kernel::Numerics::Vect3D<Type>()
	{
		return Vect3D<Type>(X, Y, Type());
	}

	template<typename Type>
		requires NumberBase<Type>
	Vect2D<Type>::operator Kernel::Numerics::Vect4D<Type>()
	{
		return Vect4D<Type>(X, Y, Type(), Type());
	}

	template<typename Type>
		requires NumberBase<Type>
	Vect3D<Type>::operator Kernel::Numerics::Vect2D<Type>()
	{
		return Vect2D<Type>(X, Y);
	}

	template<typename Type>
		requires NumberBase<Type>
	Vect3D<Type>::operator Kernel::Numerics::Vect4D<Type>()
	{
		return Vect4D<Type>(X, Y, Z, Type());
	}

	template<typename Type>
		requires NumberBase<Type>
	Vect4D<Type>::operator Kernel::Numerics::Vect2D<Type>()
	{
		return Vect2D<Type>(X, Y);
	}

	template<typename Type>
		requires NumberBase<Type>
	Vect4D<Type>::operator Kernel::Numerics::Vect3D<Type>()
	{
		return Vect3D<Type>(X, Y, Z);
	}
}