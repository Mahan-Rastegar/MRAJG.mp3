use crate::Error;

/// Random-access byte source (an SD-card file on the device, a slice on the host).
pub trait ReadAt {
    /// Fill `buf` with the bytes starting at `off`; fail if fewer are available.
    fn read_at(&self, off: u32, buf: &mut [u8]) -> Result<(), Error>;
}

impl ReadAt for [u8] {
    fn read_at(&self, off: u32, buf: &mut [u8]) -> Result<(), Error> {
        let start = off as usize;
        let end = start.checked_add(buf.len()).ok_or(Error::Io)?;
        let src = self.get(start..end).ok_or(Error::Io)?;
        buf.copy_from_slice(src);
        Ok(())
    }
}

impl<T: ReadAt + ?Sized> ReadAt for &T {
    fn read_at(&self, off: u32, buf: &mut [u8]) -> Result<(), Error> {
        (**self).read_at(off, buf)
    }
}

#[cfg(feature = "std")]
impl ReadAt for Vec<u8> {
    fn read_at(&self, off: u32, buf: &mut [u8]) -> Result<(), Error> {
        self.as_slice().read_at(off, buf)
    }
}
