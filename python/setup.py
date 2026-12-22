"""Das Paket enthält eine DLL, hängt aber nicht von der Python-Version ab: Kennzeichnung py3-none-<Plattform>."""
from setuptools import setup
from setuptools.command.bdist_wheel import bdist_wheel


class PlatformWheel(bdist_wheel):
    """Kennzeichnet das Paket als plattformabhängig."""

    def finalize_options(self):
        super().finalize_options()
        self.root_is_pure = False

    def get_tag(self):
        return "py3", "none", super().get_tag()[2]


setup(cmdclass={"bdist_wheel": PlatformWheel})
