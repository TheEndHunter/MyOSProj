using System;

namespace QemuRunner.JsonConverters
{
    [AttributeUsage(AttributeTargets.Class | AttributeTargets.Property, AllowMultiple = true, Inherited = false)]
    public sealed class TypeDiscriminatorAttribute(string discriminator) : Attribute
    {
        public string Discriminator { get; } = discriminator;
    }
}
